#include "players.hpp"

#include "gameplay/natives.hpp"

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

constexpr int scan_limit = 64;

}

bool mark_safe(vise::game::NativeInvoker game) noexcept
{
    return game.invoke_void(kSafeForNetwork, true);
}

void poll(vise::game::NativeInvoker game, State& state) noexcept
{
    state.checked = true;
    state.signed_in = false;
    state.count = 0;
    state.diag_signed = -1;
    state.diag_valid = 0;

    const auto session = read_int(game, kSignedOnline);
    if (session)
        state.diag_signed = *session ? 1 : 0;
    const bool official_online = session.has_value() && *session != 0;

    // sixm / FasterMP runs its own UDP netcode and can leave the official
    // signed-online flag false, so enumerate the network player slots either
    // way and treat any live slot as proof of a session.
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

    state.signed_in = official_online || state.diag_valid > 0 || state.count > 0;
}

}