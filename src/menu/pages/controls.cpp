#include "pages.hpp"
#include "menu/menu.hpp"

namespace veyron::pages {

static constexpr std::string_view bindings[] = {
    "Open menu", "Navigate", "Adjust value", "Select", "Go back", "Close menu", "Pin a car"
};

PageView controls_view(const Menu&) noexcept
{
    return {"Controls", static_cast<int>(std::size(bindings))};
}

Row controls_row(const Menu&, int index) noexcept
{
    return {.label = bindings[index], .kind = RowKind::binding, .binding = static_cast<std::uint8_t>(index)};
}

}
