#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

PageView search_view(const Menu& menu) noexcept
{
    return {"Search", 1 + menu.search.count};
}

Row search_row(const Menu& menu, int index) noexcept
{
    if (index == 0) {
        const auto query = menu.search.query();
        Row row{.label = query.empty() ? std::string_view("Type a car name") : query, .icon = Icon::search,
                .kind = RowKind::field,
                .note = "Backspace on an empty search goes back."};
        if (!query.empty())
            format(row, menu.search.count == 1 ? "%d result" : "%d results", menu.search.count);
        return row;
    }
    auto row = car_row(menu, menu.search.results[static_cast<std::size_t>(index - 1)]);
    if (const auto* entry = catalog::vehicle(row.vehicle))
        row.detail = catalog::classes()[entry->type].label;
    row.note = "Spawns it in front of you.";
    return row;
}

}
