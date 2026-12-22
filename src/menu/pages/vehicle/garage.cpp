#include "menu/pages/pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

template <typename List>
static int list_rows(const List& list) noexcept
{
    return list.count ? list.count : 1;
}

template <typename List>
static Row list_row(const Menu& menu, const List& list, int index, std::string_view empty,
                    std::string_view hint) noexcept
{
    if (!list.count)
        return {.label = empty, .icon = Icon::car, .kind = RowKind::info, .note = hint};
    return car_row(menu, list[static_cast<std::size_t>(index)]);
}

PageView favorites_view(const Menu& menu) noexcept
{
    return {"Favorites", list_rows(menu.preferences.favorites)};
}

Row favorites_row(const Menu& menu, int index) noexcept
{
    return list_row(menu, menu.preferences.favorites, index, "No favorites yet",
                    menu.prompts == Prompts::keyboard ? "Press F on any car to pin it here."
                                                      : "Pin cars from any list to keep them here.");
}

PageView recent_view(const Menu& menu) noexcept
{
    return {"Recent", list_rows(menu.preferences.recent)};
}

Row recent_row(const Menu& menu, int index) noexcept
{
    return list_row(menu, menu.preferences.recent, index, "No spawns yet", "Cars you spawn show up here.");
}

}
