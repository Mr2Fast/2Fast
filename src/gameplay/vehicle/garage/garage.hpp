#pragma once

#include "gameplay/vehicle/catalog/vehicles.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace veyron {

template <std::size_t Capacity>
struct VehicleList {
    std::array<std::uint16_t, Capacity> items{};
    std::uint8_t count = 0;

    static constexpr std::size_t capacity = Capacity;

    bool operator==(const VehicleList&) const = default;

    std::uint16_t operator[](std::size_t index) const noexcept
    {
        return index < count ? items[index] : catalog::no_vehicle;
    }

    bool contains(std::uint16_t vehicle) const noexcept
    {
        return std::find(items.begin(), items.begin() + count, vehicle) != items.begin() + count;
    }

    bool remove(std::uint16_t vehicle) noexcept
    {
        const auto end = items.begin() + count;
        const auto found = std::find(items.begin(), end, vehicle);
        if (found == end)
            return false;
        std::copy(found + 1, end, found);
        items[--count] = 0;
        return true;
    }

    bool add(std::uint16_t vehicle) noexcept
    {
        if (!catalog::vehicle(vehicle) || contains(vehicle) || count == Capacity)
            return false;
        items[count++] = vehicle;
        return true;
    }

    void push_front(std::uint16_t vehicle) noexcept
    {
        if (!catalog::vehicle(vehicle))
            return;
        remove(vehicle);
        if (count == Capacity)
            items[--count] = 0;
        std::copy_backward(items.begin(), items.begin() + count, items.begin() + count + 1);
        items[0] = vehicle;
        ++count;
    }
};

using Favorites = VehicleList<50>;
using Recent = VehicleList<10>;

}
