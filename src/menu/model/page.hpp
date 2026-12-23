#pragma once

#include <cstdint>

namespace fast {

enum class PageKind : std::uint8_t {
    home, player, vehicle, spawn, search, favorites, recent, classes, class_cars, spawn_options,
    teleport, world, online, server, aim, esp, settings, controls, update,
    loadout, weapon_groups, weapon_list, item_groups, item_list
};

struct PageId {
    PageKind kind = PageKind::home;
    std::uint8_t argument = 0;

    bool operator==(const PageId&) const = default;
};

}
