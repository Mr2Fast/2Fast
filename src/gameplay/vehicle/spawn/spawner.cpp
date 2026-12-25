#include "spawner.hpp"
#include "options.hpp"
#include "gameplay/natives.hpp"

#include <vise_game.hpp>

#include <cstdio>

namespace fast {

using vise::game::NativeInvoker;
using vise::NativeHandle;
using namespace vise::natives;

static constexpr std::string_view create_native_name = "VISE::_CREATE_VEHICLE";
static constexpr float search_radius = 12.f;
static constexpr std::int32_t search_flags = 71;

bool Spawner::resolve(vise::Host host) noexcept
{
    if (!create_native) {
        std::uint64_t hash = 0;
        if (host.resolve_native_name(create_native_name, &hash) == VISE_OK)
            create_native = hash;
    }
    return create_native != 0;
}

unsigned Spawner::progress() const noexcept
{
    switch (phase) {
    case Phase::loading: return 25;
    case Phase::queueing: return 50;
    case Phase::finding: return 75;
    case Phase::seating: return 90;
    default: return 0;
    }
}

ToolResult Spawner::request(vise::Host host, std::uint16_t vehicle, std::uint8_t chosen, std::uint64_t now) noexcept
{
    const auto* entry = catalog::vehicle(vehicle);
    if (!entry)
        return ToolResult::spawn_failed;
    if (phase == Phase::queueing || phase == Phase::finding || phase == Phase::seating)
        return ToolResult::spawning;
    if (phase == Phase::loading && vehicle == current) {
        options = chosen;
        return ToolResult::spawning;
    }
    {
        char message[160];
        const int n = std::snprintf(message, sizeof(message), "2Fast: spawn request %.*s hash 0x%llX",
                                    static_cast<int>(entry->name.size()), entry->name.data(),
                                    static_cast<unsigned long long>(entry->hash));
        if (n > 0)
            host.log(VISE_LOG_INFO, message);
    }
    if (!resolve(host)) {
        host.log(VISE_LOG_WARN, "2Fast: spawn unavailable - create native not resolved");
        return ToolResult::spawn_unavailable;
    }

    const NativeInvoker game(host);
    const auto player = vise::game::Player::local(game).ped_handle();
    if (!available(game, player)) {
        host.log(VISE_LOG_WARN, "2Fast: spawn request has no player ped");
        return ToolResult::no_player;
    }
    const auto driving = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, player, false);
    if (!driving) {
        host.log(VISE_LOG_WARN, "2Fast: spawn request could not read the ped's vehicle");
        return ToolResult::unavailable;
    }
    const auto anchor = driving->valid() ? *driving : player;
    const auto position = read_vec3(game, ENTITY::GET_ENTITY_COORDS, anchor, true);
    const auto heading = read_float(game, ENTITY::GET_ENTITY_HEADING, anchor);
    if (!position || !heading) {
        host.log(VISE_LOG_WARN, "2Fast: spawn request could not read coords or heading");
        return ToolResult::unavailable;
    }

    release_model(host);
    if (!game.invoke_void(STREAMING::REQUEST_MODEL, entry->hash)) {
        phase = Phase::idle;
        host.log(VISE_LOG_WARN, "2Fast: spawn model request failed");
        return ToolResult::unavailable;
    }
    current = vehicle;
    model = entry->hash;
    options = chosen;
    ped = player;
    placement = place_ahead(*position, *heading, driving->valid());
    existing = spawned = {};
    game.invoke_void(STREAMING::REQUEST_COLLISION_AT_COORD, placement.position);
    {
        char message[96];
        std::snprintf(message, sizeof(message), "2Fast: spawning %.*s hash 0x%llX",
                      static_cast<int>(entry->name.size()), entry->name.data(),
                      static_cast<unsigned long long>(entry->hash));
        host.log(VISE_LOG_INFO, message);
    }
    phase = Phase::loading;
    started = now;
    return ToolResult::spawning;
}

ToolResult Spawner::update(vise::Host host, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    switch (phase) {
    case Phase::idle:
        return ToolResult::none;
    case Phase::releasing:
        if (now >= release_at) {
            release_model(host);
            phase = Phase::idle;
        }
        return ToolResult::none;
    case Phase::loading: {
        const auto loaded = game.try_call<bool>(STREAMING::HAS_MODEL_LOADED, model);
        if (!loaded)
            return fail(host, ToolResult::unavailable);
        if (!*loaded)
            return now - started >= load_timeout ? fail(host, ToolResult::model_timeout) : ToolResult::none;
        existing = closest(host);
        phase = Phase::queueing;
        started = now;
        [[fallthrough]];
    }
    case Phase::queueing: {
        vise::NativeCall call;
        call.push_u64(model);
        call.push_vec3(placement.position);
        call.push_f32(placement.heading);
        if (!game.call_raw(create_native, call) || !call.ctx.return_count)
            return fail(host, ToolResult::spawn_failed);
        const auto taken = call.return_i32();
        if (taken == 0)
            return now - started >= queue_timeout ? fail(host, ToolResult::spawn_failed) : ToolResult::none;
        if (taken != 1)
            return fail(host, ToolResult::spawn_failed);
        phase = Phase::finding;
        started = now;
        return ToolResult::none;
    }
    case Phase::finding: {
        const auto car = closest(host);
        if (!car.valid() || car == existing)
            return now - started >= find_timeout ? fail(host, ToolResult::lost_track) : ToolResult::none;
        spawned = car;
        prepare(host, car);
        if ((options & bit(SpawnOption::warp_in)) &&
            game.invoke_void(TASK::TASK_WARP_PED_INTO_VEHICLE, ped, car, std::int32_t{-1})) {
            phase = Phase::seating;
            started = now;
            return ToolResult::none;
        }
        return finish(host, ped, now);
    }
    case Phase::seating: {
        const auto seat = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, ped, false);
        if ((seat && *seat == spawned) || now - started >= seat_timeout)
            return finish(host, ped, now);
        return ToolResult::none;
    }
    }
    return ToolResult::none;
}

ToolResult Spawner::fail(vise::Host host, ToolResult result) noexcept
{
    release_model(host);
    phase = Phase::idle;
    spawned = {};
    host.log(VISE_LOG_WARN, "2Fast: spawn failed");
    return result;
}

ToolResult Spawner::finish(vise::Host host, NativeHandle player, std::uint64_t now) noexcept
{
    retire_previous(host, player);
    previous = spawned;
    phase = Phase::releasing;
    release_at = now + release_delay;
    host.log(VISE_LOG_INFO, "2Fast: spawned");
    return ToolResult::spawned;
}

void Spawner::prepare(vise::Host host, NativeHandle car) noexcept
{
    const NativeInvoker game(host);
    game.invoke_void(ENTITY::SET_ENTITY_AS_MISSION_ENTITY, car, true, true);
    if (options & bit(SpawnOption::remove_tracker)) {
        const auto item = game.try_call<std::uint32_t>(VEHICLE::_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE, car,
                                                       tracker_slot);
        if (item && *item && *item != 0xFFFFFFFFu)
            game.invoke_void(VEHICLE::_REMOVE_MOD_ITEM_FROM_VEHICLE, car, *item);
    }
    if (options & bit(SpawnOption::ready)) {
        game.invoke_void(VEHICLE::SET_VEHICLE_DOORS_LOCKED, car, std::int32_t{1});
        game.invoke_void(VEHICLE::_SET_VEHICLE_NEEDS_KEYS, car, false);
        game.invoke_void(VEHICLE::_SET_VEHICLE_NEVER_UNLOCKS, car, false);
        vise::game::Vehicle(game, car).set_engine_on(true, true, false);
    }
}

void Spawner::retire_previous(vise::Host host, NativeHandle player) noexcept
{
    if (!(options & bit(SpawnOption::delete_previous)) || !previous.valid() || previous == spawned)
        return;
    const NativeInvoker game(host);
    if (!game.call<bool>(ENTITY::DOES_ENTITY_EXIST, previous))
        return;
    const auto seat = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, player, false);
    if (!seat || *seat == previous)
        return;
    game.invoke_void(ENTITY::SET_ENTITY_AS_MISSION_ENTITY, previous, true, true);
    game.invoke_void(ENTITY::_DELETE_ENTITY_DEFERRED, previous);
}

void Spawner::release_model(vise::Host host) noexcept
{
    if (!model)
        return;
    NativeInvoker(host).invoke_void(STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED, model);
    model = 0;
}

NativeHandle Spawner::closest(vise::Host host) noexcept
{
    const auto car = NativeInvoker(host).try_call<NativeHandle>(VEHICLE::GET_CLOSEST_VEHICLE, placement.position,
                                                                search_radius, model, search_flags);
    return car ? *car : NativeHandle{};
}

}
