#pragma once

#include "navigation.hpp"

namespace veyron {
Gamepad read_gamepad() noexcept;
void release_gamepad() noexcept;
}
