#pragma once

#include "navigation.hpp"

namespace fast {
Gamepad read_gamepad() noexcept;
void release_gamepad() noexcept;
}
