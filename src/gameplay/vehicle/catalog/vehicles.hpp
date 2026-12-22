#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace veyron::catalog {

inline constexpr std::uint16_t no_vehicle = 0xFFFF;

struct Vehicle {
    std::string_view model;
    std::string_view name;
    std::uint64_t hash;
    std::uint8_t type;
};

struct VehicleClass {
    std::string_view label;
    std::uint16_t first;
    std::uint16_t count;
};

std::span<const Vehicle> vehicles() noexcept;
std::span<const VehicleClass> classes() noexcept;

inline const Vehicle* vehicle(std::uint16_t index) noexcept
{
    const auto all = vehicles();
    return index < all.size() ? &all[index] : nullptr;
}

inline std::uint16_t find_model(std::string_view model) noexcept
{
    const auto all = vehicles();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].model == model)
            return static_cast<std::uint16_t>(i);
    }
    return no_vehicle;
}

}
