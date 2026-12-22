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
        } else if (!menu.online.signed_in) {
            row.label = "Offline";
            row.note = "No online session detected.";
        } else if (menu.online.count == 0) {
            row.label = "Online";
            row.note = "Signed in, but no other players yet.";
        } else {
            std::snprintf(status, sizeof(status), "%u player(s) online", menu.online.count);
            row.label = "Session active";
            row.note = status;
        }
        return row;
    }

    const int player = index - 1;
    if (player < 0 || player >= static_cast<int>(menu.online.count))
        return {};
    Row row{.icon = Icon::person, .kind = RowKind::action, .tool = Tool::teleport_player};
    static char label[32];
    static char coords[64];
    std::snprintf(label, sizeof(label), "Player #%u", static_cast<unsigned>(menu.online.indices[player]));
    const auto& position = menu.online.positions[player];
    std::snprintf(coords, sizeof(coords), "X %.0f  Y %.0f  Z %.0f", position[0], position[1], position[2]);
    row.label = label;
    row.note = coords;
    row.vehicle = static_cast<std::uint16_t>(menu.online.indices[player]);
    return row;
}

}