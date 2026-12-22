#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

PageView spawn_view(const Menu&) noexcept
{
    return {"Spawn", 5};
}

Row spawn_row(const Menu& menu, int index) noexcept
{
    switch (index) {
    case 0:
        return {.label = "Search", .icon = Icon::search, .kind = RowKind::link, .target = {PageKind::search},
                .note = menu.prompts == Prompts::keyboard ? "Type a name to find a car." : "Search needs a keyboard."};
    case 1: {
        Row row{.label = "Favorites", .icon = Icon::star, .kind = RowKind::link, .target = {PageKind::favorites},
                .note = "Cars you pinned from any list."};
        format(row, "%d", menu.preferences.favorites.count);
        return row;
    }
    case 2: {
        Row row{.label = "Recent", .icon = Icon::clock, .kind = RowKind::link, .target = {PageKind::recent},
                .note = "Your last ten spawns, newest first."};
        format(row, "%d", menu.preferences.recent.count);
        return row;
    }
    case 3: {
        Row row{.label = "Browse by class", .icon = Icon::car, .kind = RowKind::link, .target = {PageKind::classes},
                .note = "Every car, grouped by class."};
        format(row, "%d", static_cast<int>(catalog::classes().size()));
        return row;
    }
    default:
        return {.label = "Spawn options", .icon = Icon::sliders, .kind = RowKind::link,
                .target = {PageKind::spawn_options}, .note = "Choose what happens after a spawn."};
    }
}

}
