#include "pages.hpp"
#include "menu/menu.hpp"

namespace fast::pages {

PageView view(const Menu& menu, PageId page) noexcept
{
    switch (page.kind) {
    case PageKind::home: return home_view(menu);
    case PageKind::player: return player_view(menu);
    case PageKind::vehicle: return vehicle_view(menu);
    case PageKind::spawn: return spawn_view(menu);
    case PageKind::search: return search_view(menu);
    case PageKind::favorites: return favorites_view(menu);
    case PageKind::recent: return recent_view(menu);
    case PageKind::classes: return classes_view(menu);
    case PageKind::class_cars: return class_cars_view(menu, page.argument);
    case PageKind::spawn_options: return spawn_options_view(menu);
    case PageKind::teleport: return teleport_view(menu);
    case PageKind::world: return world_view(menu);
    case PageKind::online: return online_view(menu);
    case PageKind::server: return server_view(menu);
    case PageKind::aim: return aim_view(menu);
    case PageKind::esp: return esp_view(menu);
    case PageKind::settings: return settings_view(menu);
    case PageKind::controls: return controls_view(menu);
    case PageKind::update: return update_view(menu);
    case PageKind::loadout: return loadout_view(menu);
    case PageKind::weapon_groups: return weapon_groups_view(menu);
    case PageKind::weapon_list: return weapon_list_view(menu, page.argument);
    case PageKind::item_groups: return item_groups_view(menu);
    case PageKind::item_list: return item_list_view(menu, page.argument);
    }
    return {};
}

Row row(const Menu& menu, PageId page, int index) noexcept
{
    if (index < 0 || index >= view(menu, page).rows)
        return {};
    switch (page.kind) {
    case PageKind::home: return home_row(menu, index);
    case PageKind::player: return player_row(menu, index);
    case PageKind::vehicle: return vehicle_row(menu, index);
    case PageKind::spawn: return spawn_row(menu, index);
    case PageKind::search: return search_row(menu, index);
    case PageKind::favorites: return favorites_row(menu, index);
    case PageKind::recent: return recent_row(menu, index);
    case PageKind::classes: return classes_row(menu, index);
    case PageKind::class_cars: return class_cars_row(menu, page.argument, index);
    case PageKind::spawn_options: return spawn_options_row(menu, index);
    case PageKind::teleport: return teleport_row(menu, index);
    case PageKind::world: return world_row(menu, index);
    case PageKind::online: return online_row(menu, index);
    case PageKind::server: return server_row(menu, index);
    case PageKind::aim: return aim_row(menu, index);
    case PageKind::esp: return esp_row(menu, index);
    case PageKind::settings: return settings_row(menu, index);
    case PageKind::controls: return controls_row(menu, index);
    case PageKind::update: return update_row(menu, index);
    case PageKind::loadout: return loadout_row(menu, index);
    case PageKind::weapon_groups: return weapon_groups_row(menu, index);
    case PageKind::weapon_list: return weapon_list_row(menu, page.argument, index);
    case PageKind::item_groups: return item_groups_row(menu, index);
    case PageKind::item_list: return item_list_row(menu, page.argument, index);
    }
    return {};
}

Row car_row(const Menu& menu, std::uint16_t vehicle) noexcept
{
    Row row{.icon = Icon::car, .kind = RowKind::car, .vehicle = vehicle};
    if (const auto* entry = catalog::vehicle(vehicle)) {
        row.label = entry->name;
        row.pinned = menu.preferences.favorites.contains(vehicle);
        row.note = "Spawns it in front of you.";
    }
    return row;
}

}
