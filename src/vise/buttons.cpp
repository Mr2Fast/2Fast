#include "controls.hpp"

#include <bit>

namespace veyron {

MenuButtons menu_buttons() noexcept
{
    const auto bridge = GetModuleHandleW(L"ViceHook.dll");
    if (!bridge)
        return {};
    return {
        std::bit_cast<decltype(&blockGameInput)>(GetProcAddress(bridge, "blockGameInput")),
        std::bit_cast<decltype(&blockGameKey)>(GetProcAddress(bridge, "blockGameKey"))
    };
}

}
