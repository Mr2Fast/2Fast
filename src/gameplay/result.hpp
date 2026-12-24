#pragma once

#include <cstdint>
#include <string_view>

namespace fast {

enum class Tool : std::uint8_t {
    none, repair, wash, clear_wanted, set_time, waypoint, location, undo_teleport,
    teleport_player, dump_server, give_weapon, give_all_weapons, give_item, give_all_items,
    heal, place_category, weather, freeze_time
};

enum class ToolResult : std::uint8_t {
    none, repaired, cleared, time_set, no_vehicle, no_wanted, in_mission,
    no_player, unavailable, incomplete, unconfirmed, checking, heat_unavailable, stars_only, timed_out,
    teleported, no_waypoint, no_ground, no_undo, washed,
    spawning, spawned, model_timeout, spawn_failed, lost_track, spawn_unavailable,
    needs_keyboard, pinned, unpinned, favorites_full,
    downloading, update_installed, update_cancelled, update_failed, update_damaged, update_blocked,
    no_players, dumped, dump_empty, giving, given, give_failed, healed,
    weather_set, frozen, unfrozen
};

// Short names for logging so the verbose log stays readable.
inline constexpr std::string_view tool_name(Tool tool) noexcept
{
    switch (tool) {
    case Tool::repair: return "repair";
    case Tool::wash: return "wash";
    case Tool::clear_wanted: return "clear_wanted";
    case Tool::set_time: return "set_time";
    case Tool::waypoint: return "waypoint";
    case Tool::location: return "location";
    case Tool::undo_teleport: return "undo_teleport";
    case Tool::teleport_player: return "teleport_player";
    case Tool::dump_server: return "dump_server";
    case Tool::give_weapon: return "give_weapon";
    case Tool::give_all_weapons: return "give_all_weapons";
    case Tool::give_item: return "give_item";
    case Tool::give_all_items: return "give_all_items";
    case Tool::heal: return "heal";
    case Tool::place_category: return "place_category";
    case Tool::weather: return "weather";
    case Tool::freeze_time: return "freeze_time";
    default: return "none";
    }
}

inline constexpr std::string_view result_name(ToolResult result) noexcept
{
    switch (result) {
    case ToolResult::none: return "none";
    case ToolResult::repaired: return "repaired";
    case ToolResult::cleared: return "cleared";
    case ToolResult::time_set: return "time_set";
    case ToolResult::no_vehicle: return "no_vehicle";
    case ToolResult::no_wanted: return "no_wanted";
    case ToolResult::in_mission: return "in_mission";
    case ToolResult::no_player: return "no_player";
    case ToolResult::unavailable: return "unavailable";
    case ToolResult::incomplete: return "incomplete";
    case ToolResult::unconfirmed: return "unconfirmed";
    case ToolResult::checking: return "checking";
    case ToolResult::heat_unavailable: return "heat_unavailable";
    case ToolResult::stars_only: return "stars_only";
    case ToolResult::timed_out: return "timed_out";
    case ToolResult::teleported: return "teleported";
    case ToolResult::no_waypoint: return "no_waypoint";
    case ToolResult::no_ground: return "no_ground";
    case ToolResult::no_undo: return "no_undo";
    case ToolResult::washed: return "washed";
    case ToolResult::spawning: return "spawning";
    case ToolResult::spawned: return "spawned";
    case ToolResult::model_timeout: return "model_timeout";
    case ToolResult::spawn_failed: return "spawn_failed";
    case ToolResult::lost_track: return "lost_track";
    case ToolResult::spawn_unavailable: return "spawn_unavailable";
    case ToolResult::needs_keyboard: return "needs_keyboard";
    case ToolResult::pinned: return "pinned";
    case ToolResult::unpinned: return "unpinned";
    case ToolResult::favorites_full: return "favorites_full";
    case ToolResult::downloading: return "downloading";
    case ToolResult::update_installed: return "update_installed";
    case ToolResult::update_cancelled: return "update_cancelled";
    case ToolResult::update_failed: return "update_failed";
    case ToolResult::update_damaged: return "update_damaged";
    case ToolResult::update_blocked: return "update_blocked";
    case ToolResult::no_players: return "no_players";
    case ToolResult::dumped: return "dumped";
    case ToolResult::dump_empty: return "dump_empty";
    case ToolResult::giving: return "giving";
    case ToolResult::given: return "given";
    case ToolResult::give_failed: return "give_failed";
    case ToolResult::healed: return "healed";
    case ToolResult::weather_set: return "weather_set";
    case ToolResult::frozen: return "frozen";
    case ToolResult::unfrozen: return "unfrozen";
    default: return "unknown";
    }
}

// Weather types the menu can select, in cycle order. Matches the binary-verified
// weather hashes used by the gameplay layer.
inline constexpr int weather_count = 7;

inline constexpr std::string_view weather_name(int index) noexcept
{
    switch (index) {
    case 0: return "Sun";
    case 1: return "Hail";
    case 2: return "Rain";
    case 3: return "Snow";
    case 4: return "Fog";
    case 5: return "Thunder";
    case 6: return "Wind";
    default: return "Weather";
    }
}

}
