#include "pages.hpp"
#include "menu/menu.hpp"

namespace fast::pages {

namespace {

constexpr std::string_view style_names[] = {"Nova", "Classic", "Ghost"};

} // namespace

PageView esp_view(const Menu&) noexcept
{
    return {"Esp", 6};
}

Row esp_row(const Menu& menu, int index) noexcept
{
    const auto& esp = menu.preferences.esp;
    switch (index) {
    case 0:
        return {.label = "Esp", .icon = Icon::person, .kind = RowKind::toggle,
                .esp = esp::Field::enabled, .on = esp.enabled,
                .note = "Draw online players over the game."};
    case 1:
        return {.label = "Player markers", .icon = Icon::person, .kind = RowKind::toggle,
                .esp = esp::Field::players, .on = esp.players,
                .note = "Show markers for online players."};
    case 2:
        return {.label = "Index tags", .icon = Icon::key, .kind = RowKind::toggle, .esp = esp::Field::tags,
                .on = esp.tags, .note = "Show P# tags above each marker."};
    case 3:
        return {.label = "Distance", .icon = Icon::pin, .kind = RowKind::toggle,
                .esp = esp::Field::distance, .on = esp.distance,
                .note = "Show metres under each marker."};
    case 4:
        return {.label = "Health rail", .icon = Icon::shield, .kind = RowKind::toggle,
                .esp = esp::Field::health, .on = esp.health,
                .note = "Show a health rail beside each marker."};
    default: {
        Row row{.label = "Style", .icon = Icon::sliders, .kind = RowKind::choice,
                .esp = esp::Field::style, .note = "How the ESP is drawn."};
        const auto name = style_names[esp.style % esp::style_count];
        format(row, "%.*s", static_cast<int>(name.size()), name.data());
        return row;
    }
    }
}

}