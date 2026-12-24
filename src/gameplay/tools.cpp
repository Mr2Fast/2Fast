#include "tools.hpp"
#include "natives.hpp"

#include <vise_game.hpp>
#include <vise_story.hpp>

#include <cstdio>

namespace fast {

using vise::game::NativeInvoker;
using vise::game::Vehicle;
using vise::NativeHandle;
using namespace vise::natives;

// Weather selection cycle; order matches weather_name() in result.hpp.
static constexpr std::uint32_t weather_hashes[] = {
    vise::game::World::kWeatherSun, vise::game::World::kWeatherHail, vise::game::World::kWeatherRain,
    vise::game::World::kWeatherSnow, vise::game::World::kWeatherFog, vise::game::World::kWeatherThunder,
    vise::game::World::kWeatherWind,
};

static ToolResult current_vehicle(NativeInvoker game, NativeHandle ped, NativeHandle& vehicle) noexcept
{
    const auto handle = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, ped, false);
    if (!handle)
        return ToolResult::unavailable;
    if (!handle->valid())
        return ToolResult::no_vehicle;
    if (!available(game, *handle))
        return ToolResult::unavailable;
    vehicle = *handle;
    return ToolResult::none;
}

static ToolResult wash(NativeInvoker game, NativeHandle ped) noexcept
{
    NativeHandle handle;
    if (const auto result = current_vehicle(game, ped, handle); result != ToolResult::none)
        return result;
    return Vehicle(game, handle).wash() ? ToolResult::washed : ToolResult::unavailable;
}

static ToolResult heal(NativeInvoker game, NativeHandle ped) noexcept
{
    const auto max_hp = read_int(game, PED::GET_PED_MAX_HEALTH, ped);
    const int health = max_hp && *max_hp > 0 ? *max_hp : 200;
    if (!vise::game::Entity(game, ped).set_health(health))
        return ToolResult::unavailable;
    if (!vise::game::Ped(game, ped).set_armour_all_zones(1.f))
        return ToolResult::incomplete;
    return ToolResult::healed;
}

static ToolResult repair(NativeInvoker game, NativeHandle ped) noexcept
{
    NativeHandle handle;
    if (const auto result = current_vehicle(game, ped, handle); result != ToolResult::none)
        return result;

    const Vehicle vehicle(game, handle);
    if (!vehicle.repair())
        return ToolResult::unavailable;
    if (!vehicle.set_engine_health(1.f) || !vehicle.set_body_health(1.f) || !vehicle.set_petrol_tank_health(1.f))
        return ToolResult::incomplete;
    for (int wheel = 0; wheel < Vehicle::kScriptTyreCount; ++wheel) {
        if (!vehicle.set_tyre_fixed(wheel))
            return ToolResult::incomplete;
    }
    return vehicle.engine_health() >= 0.99f && vehicle.body_health() >= 0.99f
        ? ToolResult::repaired : ToolResult::unconfirmed;
}

ToolResult Gameplay::clear_wanted(vise::Host host, NativeHandle ped, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    const auto level = read_int(game, PLAYER::GET_PLAYER_WANTED_LEVEL, ped);
    if (!level || *level < 0 || *level > vise::game::Player::kMaxWantedLevel)
        return ToolResult::unavailable;
    if (*level && !game.invoke_void(PLAYER::CLEAR_PLAYER_WANTED_LEVEL, ped))
        return ToolResult::unavailable;

    player = ped;
    had_stars = *level > 0;
    started = now;
    check_at = now + (had_stars ? 500 : 0);
    retried = false;
    return ToolResult::checking;
}

static ToolResult set_time(NativeInvoker game, int hour) noexcept
{
    if (hour < 0 || hour > 23 || !game.invoke_void(CLOCK::SET_CLOCK_TIME, hour, 0, 0, false))
        return ToolResult::unavailable;
    return read_int(game, CLOCK::GET_CLOCK_HOURS) == hour && read_int(game, CLOCK::GET_CLOCK_MINUTES) == 0
        ? ToolResult::time_set : ToolResult::unconfirmed;
}

static ToolResult check_player(vise::Host host, NativeHandle& ped) noexcept
{
    const auto mission = vise::story::is_mission_active(host);
    if (!mission)
        return ToolResult::unavailable;
    if (*mission)
        return ToolResult::in_mission;

    const NativeInvoker game(host);
    ped = vise::game::Player::local(game).ped_handle();
    return available(game, ped) ? ToolResult::none : ToolResult::no_player;
}

ToolResult Gameplay::run(vise::Host host, Tool tool, int choice, std::uint64_t now) noexcept
{
    if (pending())
        return ToolResult::checking;
    if (tool == Tool::dump_server) {
        dump_report = dump::run(host);
        return dump_report.empty ? ToolResult::dump_empty : ToolResult::dumped;
    }
    NativeHandle ped;
    if (auto result = check_player(host, ped); result != ToolResult::none)
        return result;
    const NativeInvoker game(host);
    switch (tool) {
    case Tool::none: return ToolResult::none;
    case Tool::repair: return repair(game, ped);
    case Tool::wash: return wash(game, ped);
    case Tool::heal: return heal(game, ped);
    case Tool::clear_wanted: return clear_wanted(host, ped, now);
    case Tool::set_time: return set_time(game, choice);
    case Tool::place_category: return ToolResult::none;
    case Tool::weather: {
        if (choice < 0 || choice >= weather_count)
            return ToolResult::unavailable;
        return vise::game::World(game).set_weather(weather_hashes[choice], true)
            ? ToolResult::weather_set : ToolResult::unavailable;
    }
    case Tool::freeze_time: {
        if (frozen) {
            frozen = false;
            return ToolResult::unfrozen;
        }
        frozen = true;
        frozen_hour = (choice >= 0 && choice <= 23) ? choice : 12;
        frozen_at = now;
        if (!game.invoke_void(CLOCK::SET_CLOCK_TIME, frozen_hour, 0, 0, false))
            return ToolResult::unavailable;
        return ToolResult::frozen;
    }
    case Tool::waypoint: return travel.to_waypoint(host, ped, now);
    case Tool::location: return travel.to_landmark(host, ped, choice, now);
    case Tool::undo_teleport: return travel.undo(host, ped, now);
    case Tool::teleport_player: {
        // FasterMP stand-ins have no official slot, so resolve the choice
        // against the live snapshot first and fall back to the slot lookup.
        if (online_state && choice >= 0 && static_cast<unsigned>(choice) < online_state->count)
            return travel.to_player_at(host, ped, online_state->peds[choice], now);
        return travel.to_player(host, ped, choice, now);
    }
    case Tool::dump_server: return ToolResult::unavailable;
    case Tool::give_weapon:
    case Tool::give_all_weapons:
    case Tool::give_item:
    case Tool::give_all_items: return ToolResult::none;
    }
    return ToolResult::unavailable;
}

ToolResult Gameplay::update(vise::Host host, std::uint64_t now) noexcept
{
    if (frozen && now - frozen_at >= 2000) {
        frozen_at = now;
        const NativeInvoker game(host);
        game.invoke_void(CLOCK::SET_CLOCK_TIME, frozen_hour, 0, 0, false);
    }
    if (travel.pending())
        return travel.update(host, now);
    if (!player.valid())
        return ToolResult::none;
    if (now - started >= 4000) {
        host.log(VISE_LOG_WARN, "2Fast: heat check timed out");
        stop_heat_check();
        return ToolResult::timed_out;
    }
    if (now < check_at || heat.busy())
        return ToolResult::checking;

    const auto result = check_wanted(host, now);
    if (result != ToolResult::checking)
        stop_heat_check();
    return result;
}

ToolResult Gameplay::check_wanted(vise::Host host, std::uint64_t now) noexcept
{
    NativeHandle ped;
    if (auto result = check_player(host, ped); result != ToolResult::none)
        return result;
    if (player != ped)
        return ToolResult::no_player;

    const NativeInvoker game(host);
    const auto stars = read_int(game, PLAYER::GET_PLAYER_WANTED_LEVEL, ped);
    if (!stars || *stars < 0 || *stars > vise::game::Player::kMaxWantedLevel)
        return ToolResult::unconfirmed;
    if (*stars) {
        if (heat.running() || retried || !had_stars || !game.invoke_void(PLAYER::CLEAR_PLAYER_WANTED_LEVEL, ped))
            return ToolResult::unconfirmed;
        retried = true;
        check_at = now + 500;
        return ToolResult::checking;
    }

    if (!heat.running()) {
        vise_target_image_info_v1 target{};
        if (host.target_image(&target) != VISE_OK || vise::view(target.build) != vise::natives::kBuild ||
            target.coff_timestamp != 0x6AF783D4 || target.image_size != 184995840)
            return ToolResult::heat_unavailable;
        if (!heat.start())
            return ToolResult::heat_unavailable;
        host.log(VISE_LOG_INFO, "2Fast: checking residual heat");
        return ToolResult::checking;
    }
    const auto changed = heat.clear();
    char summary[96];
    std::snprintf(summary, sizeof(summary), "2Fast: heat check finished in %llu ms, records cleared %d",
                  now - started, changed);
    host.log(VISE_LOG_INFO, summary);
    if (changed < 0)
        return ToolResult::heat_unavailable;
    if (changed == 0)
        return had_stars ? ToolResult::stars_only : ToolResult::no_wanted;
    return ToolResult::cleared;
}

}
