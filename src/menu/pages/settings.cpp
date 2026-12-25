#include "pages.hpp"
#include "menu/menu.hpp"

namespace fast::pages {

PageView settings_view(const Menu& menu) noexcept
{
    return {"Settings", menu.update.known() ? 8 : 7};
}

static Row update_link(const Menu& menu) noexcept
{
    Row row{.label = "Update 2Fast", .icon = Icon::download, .kind = RowKind::link, .target = {PageKind::update},
            .note = "A newer version of 2Fast is out."};
    switch (menu.update.stage) {
    case update::Stage::installed:
        format(row, "Restart");
        row.note = "Restart the game to use the new version.";
        break;
    case update::Stage::downloading:
        format(row, "%d%%", menu.update.progress);
        break;
    default:
        format(row, "%s", menu.update.version.data());
        break;
    }
    return row;
}

Row settings_row(const Menu& menu, int index) noexcept
{
    if (menu.update.known()) {
        if (index == 0)
            return update_link(menu);
        --index;
    }
    switch (index) {
    case 0: {
        Row row{.label = "UI scale", .icon = Icon::scale, .kind = RowKind::choice, .setting = Setting::scale};
        format(row, "%d%%", menu.preferences.scale);
        return row;
    }
    case 1: {
        Row row{.label = "Panel opacity", .icon = Icon::opacity, .kind = RowKind::choice, .setting = Setting::opacity};
        format(row, "%d%%", menu.preferences.opacity);
        return row;
    }
    case 2:
        return {.label = "Remember toggles", .icon = Icon::save, .kind = RowKind::toggle,
                .setting = Setting::remember, .on = menu.preferences.remember_toggles};
    case 3:
        return {.label = "Vehicle photos", .icon = Icon::photo, .kind = RowKind::toggle,
                .setting = Setting::photos, .on = menu.preferences.photos};
    case 4:
        return {.label = "Check for updates", .icon = Icon::download, .kind = RowKind::toggle,
                .setting = Setting::updates, .note = "Looks for a new 2Fast on GitHub once per session.",
                .on = menu.preferences.updates};
    case 5:
        return {.label = "Online players", .icon = Icon::person, .kind = RowKind::toggle,
                .setting = Setting::online,
                .note = "Watches the online player pool once a second while on.",
                .on = menu.preferences.online_scan};
    default:
        return {.label = "Restore defaults", .icon = Icon::reset, .setting = Setting::reset};
    }
}

}
