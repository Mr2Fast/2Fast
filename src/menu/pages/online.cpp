#include "pages.hpp"
#include "menu/menu.hpp"

#include <cstdio>

namespace fast::pages {

PageView online_view(const Menu& menu) noexcept
{
    return {"Online", 1 + static_cast<int>(menu.online.count)};
}

Row online_row(const Menu& menu, int index) noexcept
{
    if (index == 0) {
        Row row{.icon = Icon::globe, .kind = RowKind::info};
        static char status[64];
        if (!menu.online.checked) {
            row.label = "Checking session";
            row.note = "Looking for a FasterMP session.";
        } else if (menu.online.signed_in && menu.online.count > 0) {
            std::snprintf(status, sizeof(status), "%u player(s) online", menu.online.count);
            row.label = "Session active";
            if (menu.online.count == 1) {
                // Only the local player turned up. Show the enumeration counters so
                // it is clear whether the official slot scan or the FasterMP pool
                // walk came up empty, instead of guessing.
                static char why[96];
                std::snprintf(why, sizeof(why), "%s; slots=%d pool=%d", status, menu.online.diag_valid,
                              menu.online.diag_pool);
                row.note = why;
            } else {
                row.note = status;
            }
        } else if (menu.online.signed_in) {
            row.label = "Online";
            row.note = "Signed in, but no other players yet.";
        } else if (menu.online.fastermp) {
            row.label = "FasterMP loaded";
            row.note = "Session running, no players detected yet.";
        } else {
            row.label = "Offline";
            row.note = "No online session detected.";
        }
        return row;
    }

    const int player = index - 1;
    if (player < 0 || player >= static_cast<int>(menu.online.count))
        return {};
    Row row{.icon = Icon::person, .kind = RowKind::action, .tool = Tool::teleport_player};
    static char label[32];
    static char coords[64];
    if (menu.online.puppets[player])
        std::snprintf(label, sizeof(label), "Player");
    else
        std::snprintf(label, sizeof(label), "Player #%u", static_cast<unsigned>(menu.online.indices[player]));
    const auto& position = menu.online.positions[player];
    std::snprintf(coords, sizeof(coords), "X %.0f  Y %.0f  Z %.0f", position[0], position[1], position[2]);
    row.label = label;
    row.note = coords;
    // The tool resolves the target from the live snapshot by list index, since
    // FasterMP stand-ins have no official slot number to carry.
    row.vehicle = static_cast<std::uint16_t>(player);
    return row;
}

}