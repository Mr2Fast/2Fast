#include "pages.hpp"
#include "menu/menu.hpp"

namespace fast::pages {

PageView world_view(const Menu&) noexcept
{
    return {"World", 3};
}

Row world_row(const Menu& menu, int index) noexcept
{
    switch (index) {
    case 0: {
        Row row{.label = "Time of day", .icon = Icon::clock, .kind = RowKind::choice, .tool = Tool::set_time,
                .note = "Use Left or Right to choose the hour."};
        format(row, "%02d:00", menu.hour);
        return row;
    }
    case 1: {
        Row row{.label = "Weather", .icon = Icon::globe, .kind = RowKind::choice, .tool = Tool::weather,
                .note = "Use Left or Right to choose the weather."};
        format(row, "%s", weather_name(menu.weather).data());
        return row;
    }
    default:
        return {.label = "Freeze time", .icon = Icon::clock, .kind = RowKind::choice, .tool = Tool::freeze_time,
                .note = "Hold the clock where it stands; select again to release it."};
    }
}

}