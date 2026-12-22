#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

static constexpr Row vehicle_rows[] = {
    {.label = "Spawn vehicle", .icon = Icon::car, .kind = RowKind::link, .target = {PageKind::spawn},
     .note = "Browse, search and pin cars to spawn."},
    {.label = "Repair vehicle", .icon = Icon::car, .tool = Tool::repair,
     .note = "Fix your current vehicle and its tires."},
    {.label = "Wash vehicle", .icon = Icon::drop, .tool = Tool::wash,
     .note = "Clean the dirt off your current vehicle."},
    {.label = "Vehicle god mode", .icon = Icon::shield, .kind = RowKind::toggle, .toggle = Toggle::vehicle_god_mode,
     .note = "Your current vehicle takes no damage."},
    {.label = "Auto flip", .icon = Icon::flip, .kind = RowKind::toggle, .toggle = Toggle::auto_flip,
     .note = "Rights your vehicle after a rollover."}
};

PageView vehicle_view(const Menu&) noexcept
{
    return {"Vehicle", static_cast<int>(std::size(vehicle_rows))};
}

Row vehicle_row(const Menu& menu, int index) noexcept
{
    auto row = vehicle_rows[index];
    row.on = row.toggle != Toggle::none && menu.enabled(row.toggle);
    return row;
}

}
