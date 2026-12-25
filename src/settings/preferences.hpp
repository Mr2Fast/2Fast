#pragma once

#include "gameplay/aim/options.hpp"
#include "gameplay/esp/options.hpp"
#include "gameplay/vehicle/garage/garage.hpp"
#include "gameplay/vehicle/spawn/options.hpp"
#include "update/version.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace fast {

// Rebindable menu keys, indexed by the Controls page:
// 0 open, 1 up, 2 down, 3 left, 4 right, 5 select, 6 back, 7 pin.
// Values are Windows virtual-key codes (VK_INSERT, VK_UP, ... VK_BACK, 'F').
inline constexpr std::array<std::uint8_t, 8> default_keys = {
    0x2D, 0x26, 0x28, 0x25, 0x27, 0x0D, 0x08, 'F'};

// Human-readable name for a virtual-key code. Named keys come from a literal;
// letters and digits use a thread-local scratch so the view stays valid.
inline std::string_view key_name(std::uint8_t key) noexcept
{
    switch (key) {
    case 0x08: return "Backspace";
    case 0x09: return "Tab";
    case 0x0D: return "Enter";
    case 0x1B: return "Esc";
    case 0x20: return "Space";
    case 0x21: return "PageUp";
    case 0x22: return "PageDown";
    case 0x23: return "End";
    case 0x24: return "Home";
    case 0x25: return "Left";
    case 0x26: return "Up";
    case 0x27: return "Right";
    case 0x28: return "Down";
    case 0x2D: return "Insert";
    case 0x2E: return "Delete";
    default: break;
    }
    static thread_local char scratch[3];
    if (key >= 'A' && key <= 'Z') {
        scratch[0] = static_cast<char>(key);
        scratch[1] = 0;
        return {scratch, 1};
    }
    if (key >= '0' && key <= '9') {
        scratch[0] = static_cast<char>(key);
        scratch[1] = 0;
        return {scratch, 1};
    }
    scratch[0] = '?';
    scratch[1] = 0;
    return {scratch, 1};
}

struct Preferences {
    std::uint8_t scale = 100;
    std::uint8_t opacity = 95;
    bool remember_toggles = true;
    // Everything that acts on the game starts off; the user turns each one on
    // in the menu. The online poll used to walk the player pools on every
    // tick and is the first thing to re-enable when chasing the
    // online-session freeze.
    bool photos = false;
    bool updates = false;
    bool online_scan = false;
    update::Version skip_update{};
    std::uint16_t toggles = 0;
    std::uint8_t spawn_options = default_spawn_options;
    std::array<std::uint8_t, 8> keys = default_keys;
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
