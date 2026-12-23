#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace fast::loadout::catalog {

struct Entry {
    std::string_view name;
    std::uint32_t hash;
};

struct Group {
    std::string_view label;
    std::uint16_t first;
    std::uint16_t count;
};

std::span<const Entry> weapons() noexcept;
std::span<const Group> weapon_groups() noexcept;
std::span<const Entry> items() noexcept;
std::span<const Group> item_groups() noexcept;

inline const Entry* weapon(std::uint16_t index) noexcept
{
    const auto all = weapons();
    return index < all.size() ? &all[index] : nullptr;
}

inline const Entry* item(std::uint16_t index) noexcept
{
    const auto all = items();
    return index < all.size() ? &all[index] : nullptr;
}

}