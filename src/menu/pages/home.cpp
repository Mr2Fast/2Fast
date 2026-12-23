#include "pages.hpp"
#include "menu/menu.hpp"

#include <cstdio>

namespace fast::pages {

static constexpr Row categories[] = {
    {.label = "Player", .icon = Icon::person, .kind = RowKind::link, .target = {PageKind::player}},
    {.label = "Vehicle", .icon = Icon::car, .kind = RowKind::link, .target = {PageKind::vehicle}},
    {.label = "Loadout", .icon = Icon::shield, .kind = RowKind::link, .target = {PageKind::loadout}},
    {.label = "Teleport", .icon = Icon::pin, .kind = RowKind::link, .target = {PageKind::teleport}},
    {.label = "World", .icon = Icon::globe, .kind = RowKind::link, .target = {PageKind::world}},
    {.label = "Online", .icon = Icon::person, .kind = RowKind::link, .target = {PageKind::online}},
    {.label = "Aim", .icon = Icon::bolt, .kind = RowKind::link, .target = {PageKind::aim}},
    {.label = "Esp", .icon = Icon::person, .kind = RowKind::link, .target = {PageKind::esp}},
    {.label = "Server files", .icon = Icon::download, .kind = RowKind::link, .target = {PageKind::server}},
    {.label = "Settings", .icon = Icon::sliders, .kind = RowKind::link, .target = {PageKind::settings}},
    {.label = "Controls", .icon = Icon::pad, .kind = RowKind::link, .target = {PageKind::controls}},
    {.label = "Close menu", .icon = Icon::exit, .kind = RowKind::close}
};

PageView home_view(const Menu&) noexcept
{
    return {"Home", static_cast<int>(std::size(categories))};
}

Row home_row(const Menu& menu, int index) noexcept
{
    Row row = categories[index];
    if (row.target.kind == PageKind::online) {
        if (!menu.online.checked) {
            std::snprintf(row.value.data(), row.value.size(), "...");
        } else if (!menu.online.signed_in) {
            std::snprintf(row.value.data(), row.value.size(), "offline");
        } else {
            std::snprintf(row.value.data(), row.value.size(), "%u online",
                          static_cast<unsigned>(menu.online.count));
        }
    }
    return row;
}

}
