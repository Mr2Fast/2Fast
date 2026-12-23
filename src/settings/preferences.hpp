#pragma once

#include "gameplay/aim/options.hpp"
#include "gameplay/esp/options.hpp"
#include "gameplay/vehicle/garage/garage.hpp"
#include "gameplay/vehicle/spawn/options.hpp"
#include "update/version.hpp"

#include <cstdint>

namespace fast {

struct Preferences {
    std::uint8_t scale = 100;
    std::uint8_t opacity = 95;
    bool remember_toggles = true;
    bool photos = true;
    bool updates = true;
    update::Version skip_update{};
    std::uint16_t toggles = 0;
    std::uint8_t spawn_options = default_spawn_options;
    aim::Options aim{};
    esp::Options esp{};
    Favorites favorites;
    Recent recent;

    bool operator==(const Preferences&) const = default;
    bool has(SpawnOption option) const noexcept { return (spawn_options & bit(option)) != 0; }
};

Preferences load_preferences() noexcept;
bool save_preferences(const Preferences& preferences) noexcept;

}
