#pragma once

#include <cstdint>

namespace fast {

enum class Tool : std::uint8_t {
    none, repair, wash, clear_wanted, set_time, waypoint, location, undo_teleport,
    teleport_player, dump_server, give_weapon, give_all_weapons, give_item, give_all_items,
    heal
};

enum class ToolResult : std::uint8_t {
    none, repaired, cleared, time_set, no_vehicle, no_wanted, in_mission,
    no_player, unavailable, incomplete, unconfirmed, checking, heat_unavailable, stars_only, timed_out,
    teleported, no_waypoint, no_ground, no_undo, washed,
    spawning, spawned, model_timeout, spawn_failed, lost_track, spawn_unavailable,
    needs_keyboard, pinned, unpinned, favorites_full,
    downloading, update_installed, update_cancelled, update_failed, update_damaged, update_blocked,
    no_players, dumped, dump_empty, giving, given, give_failed, healed
};

}
