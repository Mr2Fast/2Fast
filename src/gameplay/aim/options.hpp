#pragma once

#include <cstdint>

namespace fast::aim {

// Aim point on the target ped.
enum class Bone : std::uint8_t { head, chest, pelvis };

// Who we are allowed to lock onto.
enum class Filter : std::uint8_t { everyone, enemies, players };

// How the lock-on candidate is chosen among everything in range.
enum class Priority : std::uint8_t { nearest, crosshair, weakest };

// Identifies a single adjustable field so the menu can bind rows to options.
enum class Field : std::uint8_t {
    none, enabled, bone, range, smooth, filter, only_aiming, prediction, auto_fire,
    priority, fov, los
};

struct Options {
    bool enabled = false;
    std::uint8_t bone = static_cast<std::uint8_t>(Bone::head);
    std::uint8_t filter = static_cast<std::uint8_t>(Filter::enemies);
    std::uint8_t priority = static_cast<std::uint8_t>(Priority::nearest);
    std::uint8_t smooth = 55;   // 0 = instant snap, 100 = very smooth
    std::uint8_t range = 80;    // lock-on radius in metres
    std::uint8_t fov = 45;      // crosshair cone in degrees; 10..90, step 5
    bool only_aiming = false;   // only act while the player is aiming
    bool prediction = false;    // lead moving targets
    bool auto_fire = false;     // fire at the locked target
    bool los = false;           // require an unobstructed line of sight

    bool operator==(const Options&) const = default;
};

inline constexpr int bone_count = 3;
inline constexpr int filter_count = 3;
inline constexpr int priority_count = 3;

}