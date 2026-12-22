#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

PageView classes_view(const Menu&) noexcept
{
    return {"Browse by class", static_cast<int>(catalog::classes().size())};
}

Row classes_row(const Menu&, int index) noexcept
{
    const auto& type = catalog::classes()[index];
    Row row{.label = type.label, .icon = Icon::car, .kind = RowKind::link,
            .target = {PageKind::class_cars, static_cast<std::uint8_t>(index)}};
    format(row, "%d", type.count);
    return row;
}

PageView class_cars_view(const Menu&, int type) noexcept
{
    const auto all = catalog::classes();
    if (type < 0 || type >= static_cast<int>(all.size()))
        return {};
    return {all[type].label, all[type].count};
}

Row class_cars_row(const Menu& menu, int type, int index) noexcept
{
    return car_row(menu, static_cast<std::uint16_t>(catalog::classes()[type].first + index));
}

}
