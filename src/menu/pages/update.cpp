#include "pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

PageView update_view(const Menu& menu) noexcept
{
    if (menu.update.stage == update::Stage::installed)
        return {"Update ready", 1};
    if (!menu.update.known())
        return {"Updates", 1};
    return {"Update available", 4};
}

Row update_row(const Menu& menu, int index) noexcept
{
    const auto& status = menu.update;
    if (status.stage == update::Stage::installed)
        return {.label = "Back to menu", .icon = Icon::exit, .note = "Restart the game to use the new version.",
                .update = UpdateChoice::later};
    if (!status.known())
        return {.label = "Veyron is up to date", .icon = Icon::blank, .kind = RowKind::info};

    switch (index) {
    case 0: {
        Row row{.label = status.title.data(), .icon = Icon::blank, .kind = RowKind::info,
                .note = "Applies the next time you start the game."};
        format(row, "%s", status.current.data());
        return row;
    }
    case 1:
        return {.label = "Update now", .icon = Icon::download,
                .note = status.notes[0] ? std::string_view(status.notes.data())
                                        : std::string_view("Applies the next time you start the game."),
                .update = UpdateChoice::install};
    case 2:
        return {.label = "Later", .icon = Icon::clock, .note = "Asks again the next time you play.",
                .update = UpdateChoice::later};
    default:
        return {.label = "Skip this version", .icon = Icon::skip, .note = "Asks again when a newer version is out.",
                .update = UpdateChoice::skip};
    }
}

}
