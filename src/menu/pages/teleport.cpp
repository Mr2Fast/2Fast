#include "pages.hpp"
#include "menu/menu.hpp"
#include "gameplay/travel/landmarks.hpp"

namespace veyron::pages {

PageView teleport_view(const Menu&) noexcept
{
    return {"Teleport", 3};
}

Row teleport_row(const Menu& menu, int index) noexcept
{
    switch (index) {
    case 0:
        return {.label = "To waypoint", .icon = Icon::pin, .tool = Tool::waypoint,
                .note = "Travel to the waypoint on your map."};
    case 1: {
        Row row{.label = landmarks[menu.location].name, .icon = Icon::globe, .kind = RowKind::choice,
                .tool = Tool::location, .note = "Use Left or Right to choose a place."};
        format(row, "%d / %d", menu.location + 1, static_cast<int>(landmarks.size()));
        return row;
    }
    default:
        return {.label = "Undo teleport", .icon = Icon::reset, .tool = Tool::undo_teleport,
                .note = "Go back to where you teleported from."};
    }
}

}
