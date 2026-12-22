#pragma once

#include <cstdint>

namespace fast::aim {

// Aim point on the target ped.
enum class Bone : std::uint8_t { head, chest, pelvis };

// Who we are allowed to lock onto.
enum class Filter : std::uint8_t { everyone, enemies, players };

// Identifies a single adjustable field so the menu can bind rows to options.
enum class Field : std::uint8_t {
    none, enabled, bone, range, smooth, filter, only_aiming, prediction, auto_fire
};

struct Options {
    bool enabled = false;
    std::uint8_t bone = static_cast<std::uint8_t>(Bone::head);
    std::uint8_t filter = static_cast<std::uint8_t>(Filter::enemies);
    std::uint8_t smooth = 55;   // 0 = instant snap, 100 = very smooth
    std::uint8_t range = 80;    // lock-on radius in metres
    bool only_aiming = false;   // only act while the player is aiming
    bool prediction = false;    // lead moving targets
    bool auto_fire = false;     // fire at the locked target

    bool operator==(const Options&) const = default;
};

inline constexpr int bone_count = 3;
inline constexpr int filter_count = 3;

}