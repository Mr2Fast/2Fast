#include "pages.hpp"
#include "menu/menu.hpp"

#include <cstdio>

namespace fast::pages {

namespace {

constexpr std::string_view bone_names[] = {"Head", "Chest", "Pelvis"};
constexpr std::string_view filter_names[] = {"Everyone", "Enemies", "Players only"};
constexpr std::string_view priority_names[] = {"Nearest", "Crosshair", "Weakest"};

} // namespace

PageView aim_view(const Menu& menu) noexcept
{
    (void)menu;
    return {"Aim", 11};
}

Row aim_row(const Menu& menu, int index) noexcept
{
    const auto& aim = menu.preferences.aim;
    switch (index) {
    case 0:
        return {.label = "Aimbot", .icon = Icon::bolt, .kind = RowKind::toggle, .aim = aim::Field::enabled,
                .on = aim.enabled, .note = "Lock the camera onto the closest valid target."};
    case 1: {
        Row row{.label = "Aim bone", .icon = Icon::person, .kind = RowKind::choice, .aim = aim::Field::bone,
                .note = "Where the aimbot points."};
        const auto name = bone_names[aim.bone % aim::bone_count];
        format(row, "%.*s", static_cast<int>(name.size()), name.data());
        return row;
    }
    case 2: {
        Row row{.label = "Aim range", .icon = Icon::pin, .kind = RowKind::choice, .aim = aim::Field::range,
                .note = "How far it will lock on."};
        format(row, "%d m", aim.range);
        return row;
    }
    case 3: {
        Row row{.label = "Smoothness", .icon = Icon::sliders, .kind = RowKind::choice, .aim = aim::Field::smooth,
                .note = "0 snaps instantly, 100 is very smooth."};
        format(row, "%d%%", aim.smooth);
        return row;
    }
    case 4: {
        Row row{.label = "Target filter", .icon = Icon::globe, .kind = RowKind::choice, .aim = aim::Field::filter,
                .note = "Who it is allowed to lock onto."};
        const auto name = filter_names[aim.filter % aim::filter_count];
        format(row, "%.*s", static_cast<int>(name.size()), name.data());
        return row;
    }
    case 5:
        return {.label = "Only while aiming", .icon = Icon::pad, .kind = RowKind::toggle,
                .aim = aim::Field::only_aiming, .on = aim.only_aiming,
                .note = "Only steer the camera while you are aiming."};
    case 6:
        return {.label = "Prediction", .icon = Icon::clock, .kind = RowKind::toggle, .aim = aim::Field::prediction,
                .on = aim.prediction, .note = "Lead moving targets."};
    case 7:
        return {.label = "Auto-fire", .icon = Icon::shield, .kind = RowKind::toggle, .aim = aim::Field::auto_fire,
                .on = aim.auto_fire, .note = "Fire at the locked target."};
    case 8: {
        Row row{.label = "Lock priority", .icon = Icon::star, .kind = RowKind::choice,
                .aim = aim::Field::priority, .note = "Which target wins the lock."};
        const auto name = priority_names[aim.priority % aim::priority_count];
        format(row, "%.*s", static_cast<int>(name.size()), name.data());
        return row;
    }
    case 9: {
        Row row{.label = "Aim cone", .icon = Icon::globe, .kind = RowKind::choice, .aim = aim::Field::fov,
                .note = "Only lock targets inside this cone."};
        format(row, "%d\u00B0", aim.fov);
        return row;
    }
    default:
        return {.label = "Line of sight", .icon = Icon::shield, .kind = RowKind::toggle,
                .aim = aim::Field::los, .on = aim.los,
                .note = "Only lock targets you can actually see."};
    }
}

}