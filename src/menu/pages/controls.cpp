#include "pages.hpp"
#include "menu/menu.hpp"

namespace fast::pages {

// One row per rebindable key; the overlay renders the current key name and the
// rebind prompt, so this page only carries labels and the key index.
static constexpr std::string_view actions[] = {
    "Open menu", "Move up", "Move down", "Adjust left", "Adjust right", "Select", "Go back", "Pin vehicle"
};

PageView controls_view(const Menu&) noexcept
{
    return {"Controls", static_cast<int>(std::size(actions))};
}

Row controls_row(const Menu&, int index) noexcept
{
    return {.label = actions[index], .kind = RowKind::binding, .binding = static_cast<std::uint8_t>(index)};
}

}