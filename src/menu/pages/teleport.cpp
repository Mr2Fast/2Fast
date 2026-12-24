#include "pages.hpp"
#include "menu/menu.hpp"
#include "gameplay/travel/landmarks.hpp"

namespace fast::pages {

PageView teleport_view(const Menu&) noexcept
{
    return {"Teleport", 4};
}

Row teleport_row(const Menu& menu, int index) noexcept
{
    switch (index) {
    case 0:
        return {.label = "To waypoint", .icon = Icon::pin, .tool = Tool::waypoint,
                .note = "Travel to the waypoint on your map."};
    case 1: {
        const auto& category = place_categories[menu.place_category];
        Row row{.label = category.name, .icon = Icon::globe, .kind = RowKind::choice,
                .tool = Tool::place_category, .note = "Use Left or Right to choose a category of places."};
        format(row, "%d / %d", menu.place_category + 1, static_cast<int>(place_categories.size()));
        return row;
    }
    case 2: {
        const auto& category = place_categories[menu.place_category];
        Row row{.label = landmarks[category.first + menu.location].name, .icon = Icon::globe,
                .kind = RowKind::choice, .tool = Tool::location,
                .note = "Use Left or Right to choose a place."};
        format(row, "%d / %d", menu.location + 1, static_cast<int>(category.count));
        return row;
    }
    default:
        return {.label = "Undo teleport", .icon = Icon::reset, .tool = Tool::undo_teleport,
                .note = "Go back to where you teleported from."};
    }
}

}