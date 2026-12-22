#pragma once

#include <cstdint>

namespace fast::esp {

// Visual treatments for the ESP overlay. "nova" is the house style: blush
// diamond markers with slanted ticks and a side health rail, deliberately
// unlike the plain boxes most menus ship with.
enum class Style : std::uint8_t { nova, classic, ghost };

// Identifies a single adjustable field so the menu can bind rows to options.
enum class Field : std::uint8_t {
    none, enabled, players, tags, distance, health, style
};

struct Options {
    bool enabled = false;
    bool players = true;    // draw online player markers
    bool tags = true;       // draw the P# index tag above each marker
    bool distance = true;   // draw the distance in metres below each marker
    bool health = true;     // draw the health rail / bar
    std::uint8_t style = static_cast<std::uint8_t>(Style::nova);

    bool operator==(const Options&) const = default;
};

inline constexpr int style_count = 3;

}