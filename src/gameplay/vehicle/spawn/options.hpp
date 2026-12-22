#pragma once

#include <cstdint>

namespace veyron {

enum class SpawnOption : std::uint8_t { none, warp_in, delete_previous, ready, remove_tracker };

constexpr std::uint8_t bit(SpawnOption option) noexcept
{
    return option == SpawnOption::none ? 0 : static_cast<std::uint8_t>(1u << (static_cast<unsigned>(option) - 1));
}

inline constexpr std::uint8_t default_spawn_options = bit(SpawnOption::warp_in) | bit(SpawnOption::delete_previous) |
                                                      bit(SpawnOption::ready) | bit(SpawnOption::remove_tracker);

}
