#include "pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

static constexpr Row player_rows[] = {
    {.label = "Clear wanted & heat", .icon = Icon::star, .tool = Tool::clear_wanted,
     .note = "Clear stars and lingering police heat."},
    {.label = "God mode", .icon = Icon::shield, .kind = RowKind::toggle, .toggle = Toggle::god_mode,
     .note = "Take no damage while this is on."},
    {.label = "Never wanted", .icon = Icon::star, .kind = RowKind::toggle, .toggle = Toggle::never_wanted,
     .note = "Stars never build up while this is on."},
    {.label = "Infinite stamina", .icon = Icon::bolt, .kind = RowKind::toggle, .toggle = Toggle::infinite_stamina,
     .note = "Sprint without running out of stamina."}
};

PageView player_view(const Menu&) noexcept
{
    return {"Player", static_cast<int>(std::size(player_rows))};
}

Row player_row(const Menu& menu, int index) noexcept
{
    auto row = player_rows[index];
    row.on = row.toggle != Toggle::none && menu.enabled(row.toggle);
    return row;
}

}
