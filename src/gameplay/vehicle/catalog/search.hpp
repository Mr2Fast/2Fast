#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace veyron::catalog {

inline constexpr std::size_t max_query = 24;
inline constexpr std::size_t max_results = 50;

std::size_t search(std::string_view query, std::span<std::uint16_t> results) noexcept;

}
