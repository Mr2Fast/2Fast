#include "players.hpp"

#include "pools.hpp"
#include "gameplay/natives.hpp"

#include <utility>

namespace fast::online {

namespace {

// Verified FasterMP / GTA VI native hashes. These are used as raw hashes on
// purpose: NETWORK_SET_SCRIPT_IS_SAFE_FOR_NETWORK_GAME lives in the SDK's MISC
// namespace, and there are no name/position string natives to call directly.
constexpr std::uint64_t kSignedOnline = 0x68F3A3FA45CE9514ULL;
constexpr std::uint64_t kIndexValid = 0xA1256E98DAA5A109ULL;
constexpr std::uint64_t kPlayerActive = 0x968C1ECA47202CF2ULL;
constexpr std::uint64_t kPlayerPed = 0x2DFE46C8D8A0DAA1ULL;
constexpr std::uint64_t kEntityCoords = 0x6C660BB25792A0F9ULL;
constexpr std::uint64_t kSafeForNetwork = 0x7A229EFFC2F1539CULL;
constexpr std::uint64_t kPlayerPedId = 0x6471F11FF69D8A77ULL;  // PLAYER::PLAYER_PED_ID
constexpr std::uint64_t kEntityModel = 0x6DEF2C9A2589560CULL;  // ENTITY::GET_ENTITY_MODEL
constexpr std::uint64_t kIsAPed = 0xD225B15A307E896EULL;       // ENTITY::IS_ENTITY_A_PED
constexpr std::uint64_t kIsHuman = 0x566D8862467FF9E2ULL;      // PED::IS_PED_HUMAN

// FasterMP spawns each remote stand-in with the remote player's real ped model;
// when a client cannot send one, sixm falls back to the player's own model
// (world.rs PLAYER_MODEL_FALLBACK). Matching the local model or that fallback
// keeps ambient traffic peds out of the list.
constexpr std::uint64_t kPlayerModelFallback = 0xfbf1daed1545b75dULL;

constexpr int scan_limit = 64;
constexpr unsigned pool_limit = 512;

double dist2(const std::array<float, 3>& position, const vise::Vec3& origin) noexcept
{
    const double dx = position[0] - origin.x;
    const double dy = position[1] - origin.y;
    const double dz = position[2] - origin.z;
    return dx * dx + dy * dy + dz * dz;
}

}  // namespace

bool mark_safe(vise::game::NativeInvoker game) noexcept
{
    return game.invoke_void(kSafeForNetwork, true);
}

void poll(vise::game::NativeInvoker game, State& state) noexcept
{
    state.checked = true;
    state.official_online = false;
    state.fastermp = false;
    state.count = 0;
    state.diag_signed = -1;
    state.diag_valid = 0;
    state.diag_pool = 0;
    state.diag_puppets = 0;
    state.puppets = {};

    // Official signed-online flag. sixm can leave it false while still running
    // its own netcode, so the slots are enumerated either way below.
    const auto session = read_int(game, kSignedOnline);
    if (session)
        state.diag_signed = *session ? 1 : 0;
    state.official_online = session.has_value() && *session != 0;

    for (int index = 0; index < scan_limit && state.count < max_players; ++index) {
        const auto valid = read_int(game, kIndexValid, index);
        if (!valid || !*valid)
            continue;
        ++state.diag_valid;
        const auto active = read_int(game, kPlayerActive, index);
        if (!active || !*active)
            continue;
        const auto ped = game.try_call<vise::NativeHandle>(kPlayerPed, index);
        if (!ped || !ped->valid())
            continue;
        const auto position = read_vec3(game, kEntityCoords, *ped, true);
        if (!position)
            continue;
        state.indices[state.count] = static_cast<std::uint8_t>(index);
        state.positions[state.count] = {position->x, position->y, position->z};
        state.peds[state.count] = *ped;
        ++state.count;
    }

    // FasterMP stand-in scan. The mod keeps live entities in its own pool
    // instead of the official slots, so read that pool directly and keep the
    // peds that look like players: alive human peds carrying the local model.
    state.fastermp = pools::fastermp_loaded();
    if (state.count > 0 || state.fastermp) {
        // Local ped and model: used to exclude our own stand-in from the pool
        // and to recognise remote peds that carry the same model, and as the
        // sorting origin. Only fetched when there is a pool to walk or a list
        // to sort, so a plain offline game costs no entity natives.
        const auto local = game.try_call<vise::NativeHandle>(kPlayerPedId);
        std::uint64_t local_model = kPlayerModelFallback;
        if (local && local->valid()) {
            if (const auto model = read_u64(game, kEntityModel, *local))
                local_model = *model;
            if (const auto position = read_vec3(game, kEntityCoords, *local, true))
                state.local = *position;
        }
        if (state.fastermp && state.count < max_players) {
            vise::NativeHandle guids[pool_limit];
            unsigned seen = 0;
            if (pools::ped_guids(guids, pool_limit, seen)) {
                state.diag_pool = static_cast<int>(seen);
                for (unsigned i = 0; i < seen && state.count < max_players; ++i) {
                    const vise::NativeHandle handle = guids[i];
                    if (!handle.valid())
                        continue;
                    if (local && local->valid() && handle.lo == local->lo && handle.hi == local->hi)
                        continue;  // our own ped is in the pool too
                    if (!available(game, handle))
                        continue;
                    const auto is_ped = read_int(game, kIsAPed, handle);
                    if (!is_ped || !*is_ped)
                        continue;
                    const auto human = read_int(game, kIsHuman, handle);
                    if (!human || !*human)
                        continue;
                    const auto model = read_u64(game, kEntityModel, handle);
                    const std::uint64_t model_value = model.value_or(0);
                    if (model_value != local_model && model_value != kPlayerModelFallback)
                        continue;
                    const auto position = read_vec3(game, kEntityCoords, handle, true);
                    if (!position)
                        continue;
                    state.indices[state.count] = 0;  // stand-ins have no official slot
                    state.positions[state.count] = {position->x, position->y, position->z};
                    state.peds[state.count] = handle;
                    state.puppets[state.count] = true;
                    ++state.count;
                    ++state.diag_puppets;
                }
            }
        }
    }

    // Order nearest-first from the local ped. Insertion sort keeps entries
    // stable when distances tie.
    const vise::Vec3 origin = state.local;
    for (unsigned a = 1; a < state.count; ++a) {
        while (a > 0) {
            if (dist2(state.positions[a - 1], origin) <= dist2(state.positions[a], origin))
                break;
            std::swap(state.indices[a], state.indices[a - 1]);
            std::swap(state.puppets[a], state.puppets[a - 1]);
            std::swap(state.peds[a], state.peds[a - 1]);
            for (int k = 0; k < 3; ++k)
                std::swap(state.positions[a][k], state.positions[a - 1][k]);
            --a;
        }
    }

    state.signed_in = state.official_online || state.count > 0;
}

}  // namespace fast::online