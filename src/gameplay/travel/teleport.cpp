#include "teleport.hpp"
#include "landmarks.hpp"
#include "gameplay/natives.hpp"

#include <algorithm>
#include <cstdio>

namespace fast {

using vise::game::NativeInvoker;
using vise::NativeHandle;
using vise::Vec3;
using namespace vise::natives;

static constexpr float probe_height = 1000.f;
static constexpr float focus_height = 50.f;
static constexpr std::uint64_t scene_wait = 2500;
static constexpr std::uint64_t ground_timeout = 8000;
static constexpr std::uint64_t settle_timeout = 1500;

ToolResult Teleport::to_waypoint(vise::Host host, NativeHandle ped, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    const auto active = read_int(game, MAP::IS_WAYPOINT_ACTIVE);
    if (!active)
        return ToolResult::unavailable;
    if (!*active)
        return ToolResult::no_waypoint;
    const auto waypoint = read_vec3(game, MAP::_GET_WAYPOINT_COORDS);
    if (!waypoint)
        return ToolResult::unavailable;
    return start(host, ped, {waypoint->x, waypoint->y, probe_height}, std::nullopt, std::nullopt, true, now);
}

ToolResult Teleport::to_landmark(vise::Host host, NativeHandle ped, int index, std::uint64_t now) noexcept
{
    if (index < 0 || index >= static_cast<int>(landmarks.size()))
        return ToolResult::unavailable;
    const auto& place = landmarks[index];
    return start(host, ped, {place.x, place.y, probe_height}, place.fallback_z, std::nullopt, true, now);
}

ToolResult Teleport::undo(vise::Host host, NativeHandle ped, std::uint64_t now) noexcept
{
    if (!back)
        return ToolResult::no_undo;
    return start(host, ped, back->position, std::nullopt, back->heading, false, now);
}

ToolResult Teleport::to_player(vise::Host host, NativeHandle ped, int index, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    const auto other = game.try_call<NativeHandle>(PLAYER::GET_PLAYER_PED, index);
    if (!other || !other->valid())
        return ToolResult::no_player;
    const auto position = read_vec3(game, ENTITY::GET_ENTITY_COORDS, *other, true);
    if (!position)
        return ToolResult::no_player;
    return start(host, ped, {position->x, position->y, position->z}, position->z, std::nullopt, true, now);
}

ToolResult Teleport::to_player_at(vise::Host host, NativeHandle ped, NativeHandle target, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    if (!available(game, target))
        return ToolResult::no_player;
    const auto position = read_vec3(game, ENTITY::GET_ENTITY_COORDS, target, true);
    if (!position)
        return ToolResult::no_player;
    return start(host, ped, {position->x, position->y, position->z}, position->z, std::nullopt, true, now);
}

ToolResult Teleport::start(vise::Host host, NativeHandle ped, Vec3 destination, std::optional<float> fallback_z,
                           std::optional<float> heading, bool find_ground, std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    {
        char line[128];
        std::snprintf(line, sizeof(line), "2Fast: teleport request -> %.0f, %.0f, %.0f ground=%d",
                      destination.x, destination.y, destination.z, find_ground ? 1 : 0);
        host.log(VISE_LOG_INFO, line);
    }
    if (read_int(game, STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS) != 0) {
        host.log(VISE_LOG_WARN, "2Fast: teleport blocked, player switch in progress or unreadable");
        return ToolResult::unavailable;
    }
    const auto car = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, ped, false);
    if (!car) {
        host.log(VISE_LOG_WARN, "2Fast: teleport blocked, no ped/vehicle handle");
        return ToolResult::unavailable;
    }
    const auto entity = car->valid() && available(game, *car) ? *car : ped;
    const auto position = read_vec3(game, ENTITY::GET_ENTITY_COORDS, entity, true);
    const auto current_heading = read_float(game, ENTITY::GET_ENTITY_HEADING, entity);
    if (!position || !current_heading || !vise::game::Entity(game, entity).freeze_entity_position(true)) {
        host.log(VISE_LOG_WARN, "2Fast: teleport blocked, could not read or freeze the entity");
        return ToolResult::unavailable;
    }

    target = entity;
    in_vehicle = entity != ped;
    origin = {*position, *current_heading};
    goal = destination;
    fallback = fallback_z;
    facing = heading.value_or(*current_heading);
    ground = find_ground;
    placed = false;
    started = now;
    percent = 0;

    const vise::game::Streaming streaming(game);
    const Vec3 focus{goal.x, goal.y, ground ? fallback.value_or(focus_height) : goal.z};
    streaming.set_focus_pos_and_vel(focus);
    streaming.request_collision_at_coord(focus);
    if (!streaming.load_scene_start_sphere(focus, 80.f))
        host.log(VISE_LOG_WARN, "2Fast: teleport scene load did not start, waiting on collision");
    return ToolResult::checking;
}

std::optional<float> Teleport::landing(NativeInvoker game, std::uint64_t elapsed) const noexcept
{
    const vise::game::Streaming streaming(game);
    const bool loaded = elapsed >= scene_wait || streaming.is_load_scene_loaded();
    if (!ground)
        return loaded ? std::optional{goal.z} : std::nullopt;

    streaming.request_collision_at_coord({goal.x, goal.y, fallback.value_or(focus_height)});
    const auto floor = vise::game::World(game).get_ground_z({goal.x, goal.y, probe_height});
    if (!floor || *floor < -200.f)
        return elapsed >= ground_timeout ? fallback : std::nullopt;
    if (!loaded)
        return std::nullopt;
    const auto water = vise::game::Water(game).get_water_height_no_waves({goal.x, goal.y, *floor});
    return std::max(*floor, water.value_or(*floor)) + (in_vehicle ? 1.f : 0.6f);
}

ToolResult Teleport::update(vise::Host host, std::uint64_t now) noexcept
{
    if (!pending())
        return ToolResult::none;
    const NativeInvoker game(host);
    if (!game.call<bool>(ENTITY::DOES_ENTITY_EXIST, target)) {
        host.log(VISE_LOG_WARN, "2Fast: teleport target stopped existing mid-move");
        finish(host);
        return ToolResult::no_player;
    }

    const auto elapsed = now - started;
    if (!placed) {
        const auto z = landing(game, elapsed);
        if (!z) {
            if (elapsed < ground_timeout) {
                percent = static_cast<unsigned>(std::min<std::uint64_t>(90, elapsed * 90 / ground_timeout));
                return ToolResult::checking;
            }
            host.log(VISE_LOG_WARN, "2Fast: teleport gave up looking for ground, using fallback");
            finish(host);
            return ToolResult::no_ground;
        }
        if (!vise::game::Entity(game, target).teleport({goal.x, goal.y, *z}, facing)) {
            host.log(VISE_LOG_WARN, "2Fast: teleport native refused the move");
            finish(host);
            return ToolResult::unavailable;
        }
        {
            char line[128];
            std::snprintf(line, sizeof(line), "2Fast: teleport placed at %.0f, %.0f, %.0f", goal.x, goal.y, *z);
            host.log(VISE_LOG_INFO, line);
        }
        placed = true;
        placed_at = now;
        percent = 95;
        return ToolResult::checking;
    }

    if (now - placed_at < settle_timeout &&
        !game.call<bool>(ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY, target))
        return ToolResult::checking;
    host.log(VISE_LOG_INFO, "2Fast: teleport finished");
    finish(host);
    return ToolResult::teleported;
}

void Teleport::cancel(vise::Host host) noexcept
{
    if (pending())
        finish(host);
}

void Teleport::finish(vise::Host host) noexcept
{
    const NativeInvoker game(host);
    if (game.call<bool>(ENTITY::DOES_ENTITY_EXIST, target)) {
        vise::game::Entity(game, target).freeze_entity_position(false);
        if (placed && in_vehicle && ground)
            vise::game::Vehicle(game, target).set_on_ground_properly(false, 0, false);
    }
    const vise::game::Streaming streaming(game);
    streaming.load_scene_stop();
    streaming.clear_focus();
    if (placed)
        back = origin;
    target = {};
    placed = false;
    percent = 0;
}

}
