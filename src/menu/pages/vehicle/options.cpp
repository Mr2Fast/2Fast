#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

static constexpr Row option_rows[] = {
    {.label = "Warp in", .icon = Icon::person, .kind = RowKind::toggle, .option = SpawnOption::warp_in,
     .note = "Put you in the driver seat."},
    {.label = "Delete previous", .icon = Icon::trash, .kind = RowKind::toggle,
     .option = SpawnOption::delete_previous, .note = "Remove the last car you spawned."},
    {.label = "Unlocked & ready", .icon = Icon::key, .kind = RowKind::toggle, .option = SpawnOption::ready,
     .note = "Unlocked, no hotwire, engine running."},
    {.label = "Remove tracker", .icon = Icon::pin, .kind = RowKind::toggle, .option = SpawnOption::remove_tracker,
     .note = "Take out any tracker fitted to the car."}
};

PageView spawn_options_view(const Menu&) noexcept
{
    return {"Spawn options", static_cast<int>(std::size(option_rows))};
}

Row spawn_options_row(const Menu& menu, int index) noexcept
{
    auto row = option_rows[index];
    row.on = menu.preferences.has(row.option);
    return row;
}

}
