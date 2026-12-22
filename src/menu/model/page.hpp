#pragma once

#include <cstdint>

namespace veyron {

enum class PageKind : std::uint8_t {
    home, player, vehicle, spawn, search, favorites, recent, classes, class_cars, spawn_options,
    teleport, world, settings, controls, update
};

struct PageId {
    PageKind kind = PageKind::home;
    std::uint8_t argument = 0;

    bool operator==(const PageId&) const = default;
};

}
