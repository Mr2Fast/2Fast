#include "pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

PageView world_view(const Menu&) noexcept
{
    return {"World", 1};
}

Row world_row(const Menu& menu, int) noexcept
{
    Row row{.label = "Time of day", .icon = Icon::clock, .kind = RowKind::choice, .tool = Tool::set_time,
            .note = "Use Left or Right to choose the hour."};
    format(row, "%02d:00", menu.hour);
    return row;
}

}
