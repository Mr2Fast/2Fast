#include "symbols.hpp"

#include <algorithm>
#include <cstdio>

namespace fast::ui {

static bool teleporting(Tool tool) noexcept
{
    return tool == Tool::waypoint || tool == Tool::location || tool == Tool::undo_teleport ||
           tool == Tool::teleport_player;
}

static bool success(ToolResult result) noexcept
{
    switch (result) {
    case ToolResult::repaired:
    case ToolResult::cleared:
    case ToolResult::time_set:
    case ToolResult::stars_only:
    case ToolResult::teleported:
    case ToolResult::washed:
    case ToolResult::healed:
    case ToolResult::dumped:
    case ToolResult::spawned:
    case ToolResult::pinned:
    case ToolResult::unpinned:
    case ToolResult::update_installed:
    case ToolResult::given:
        return true;
    default:
        return false;
    }
}

static std::string_view message(const Menu& menu, const Row& row, char* buffer, std::size_t size) noexcept
{
    switch (menu.result) {
    case ToolResult::repaired: return "Vehicle repaired";
    case ToolResult::washed: return "Vehicle washed";
    case ToolResult::healed: return "Health and armour restored";
    case ToolResult::cleared: return "Wanted level and heat cleared";
    case ToolResult::checking: return teleporting(row.tool) ? "Teleporting" : "Checking heat";
    case ToolResult::teleported: return "Teleported";
    case ToolResult::no_waypoint: return "Set a map waypoint first";
    case ToolResult::no_ground: return "No ground found there";
    case ToolResult::no_undo: return "Nothing to undo yet";
    case ToolResult::timed_out: return "Heat check timed out";
    case ToolResult::heat_unavailable: return "Heat clear unavailable";
    case ToolResult::stars_only: return "Stars cleared. No heat found.";
    case ToolResult::time_set: return "Time set";
    case ToolResult::no_vehicle: return "Enter a vehicle first";
    case ToolResult::no_wanted: return "No stars or heat found";
    case ToolResult::in_mission: return "Free roam only";
    case ToolResult::no_player: return "Player unavailable";
    case ToolResult::no_players: return "No other players online";
    case ToolResult::dumped: return "Server files dumped";
    case ToolResult::dump_empty: return "No server resources found";
    case ToolResult::unavailable: return "Unavailable right now";
    case ToolResult::incomplete:
        return row.tool == Tool::heal ? "Health restored, armour didn't take" : "Repair incomplete";
    case ToolResult::unconfirmed: return "Could not confirm the change";
    case ToolResult::spawning: return "Spawning";
    case ToolResult::spawned:
        if (const auto* entry = catalog::vehicle(menu.spawned)) {
            const int length = std::snprintf(buffer, size, "Spawned %.*s", static_cast<int>(entry->name.size()),
                                             entry->name.data());
            if (length > 0)
                return {buffer, std::min(static_cast<std::size_t>(length), size - 1)};
        }
        return "Spawned";
    case ToolResult::model_timeout: return "The model didn't load";
    case ToolResult::spawn_failed: return "Spawn failed";
    case ToolResult::lost_track: return "Spawned, but lost track of it";
    case ToolResult::spawn_unavailable: return "Spawn unavailable in this build";
    case ToolResult::giving: return "Giving";
    case ToolResult::given: return "Given";
    case ToolResult::give_failed: return "Give failed";
    case ToolResult::needs_keyboard: return "Search needs a keyboard";
    case ToolResult::pinned: return "Pinned to favorites";
    case ToolResult::unpinned: return "Removed from favorites";
    case ToolResult::favorites_full: return "Favorites are full";
    case ToolResult::downloading: return "Downloading";
    case ToolResult::update_installed: return "Installed. Restart the game to use it.";
    case ToolResult::update_cancelled: return "Download cancelled";
    case ToolResult::update_failed: return "Download failed, try again";
    case ToolResult::update_damaged: return "Download was damaged, try again";
    case ToolResult::update_blocked: return "Couldn't replace 2Fast.asi";
    case ToolResult::none: return row.note;
    }
    return {};
}

void tool_note(const Drawing& d, const Menu& menu, const Row& row, float y) noexcept
{
    char buffer[64];
    const auto text = message(menu, row, buffer, sizeof(buffer));
    const bool waiting = menu.result == ToolResult::checking || menu.result == ToolResult::spawning ||
                         menu.result == ToolResult::giving || menu.result == ToolResult::downloading;
    if (menu.result == ToolResult::none || waiting) {
        d.text(text, 22, y, 16, muted, VISE_TEXT_ALIGN_LEFT, Face::body);
        if (waiting) {
            d.rect(164, y - 2, 194, 4, white.alpha(0.2f));
            if (menu.progress)
                d.rect(164, y - 2, 1.94f * menu.progress, 4, pink);
        }
        return;
    }
    const bool good = success(menu.result);
    const Color accent = good ? Color{0.56f, 0.95f, 0.81f} : pink;
    if (good) {
        d.path({{23, y}, {28, y + 5}, {37, y - 5}}, accent, 2.5f);
    } else {
        d.arc(30, y, 8, 0, 6.29f, accent, 1.8f);
        d.circle(30, y - 3.5f, 1.2f, accent);
        d.rect(29, y - 1, 2, 5, accent);
    }
    d.text(text, 47, y, text.size() > 34 ? 15.f : 17.f, white);
}

}
