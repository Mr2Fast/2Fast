#pragma once

#include "navigation.hpp"

#include <span>

namespace veyron {
inline constexpr std::uint64_t dualsense_id = 1ULL << 33;
Gamepad decode_dualsense(std::span<const std::uint8_t> report) noexcept;
}
