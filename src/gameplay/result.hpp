#pragma once

#include <cstdint>

namespace veyron {

enum class Tool : std::uint8_t { none, repair, wash, clear_wanted, set_time, waypoint, location, undo_teleport };

enum class ToolResult : std::uint8_t {
    none, repaired, cleared, time_set, no_vehicle, no_wanted, in_mission,
    no_player, unavailable, incomplete, unconfirmed, checking, heat_unavailable, stars_only, timed_out,
    teleported, no_waypoint, no_ground, no_undo, washed,
    spawning, spawned, model_timeout, spawn_failed, lost_track, spawn_unavailable,
    needs_keyboard, pinned, unpinned, favorites_full,
    downloading, update_installed, update_cancelled, update_failed, update_damaged, update_blocked
};

}
