#pragma once

#include "catalog.hpp"
#include "gameplay/result.hpp"

#include <vise.hpp>

#include <cstdint>

namespace fast::loadout {

class Giver {
public:
    static constexpr std::uint64_t stagger = 60;
    static constexpr std::uint64_t verify_delay = 250;
    static constexpr int layouts = 3;
    static constexpr int max_pending = 64;

    ToolResult request(vise::Host host, Tool tool, int index, std::uint64_t now) noexcept;
    ToolResult update(vise::Host host, std::uint64_t now) noexcept;

    bool busy() const noexcept { return phase != Phase::idle; }
    unsigned progress() const noexcept;

private:
    enum class Phase : std::uint8_t { idle, granting, verifying };
    enum class Kind : std::uint8_t { weapon, item };

    struct Pending {
        std::uint16_t entry = 0;
        bool confirmed = false;
    };

    ToolResult finish(ToolResult result) noexcept;
    bool give(vise::Host host, const Pending& pending) noexcept;
    bool confirmed(vise::Host host, const Pending& pending) noexcept;

    Phase phase = Phase::idle;
    Kind kind = Kind::weapon;
    Pending queue[max_pending]{};
    std::uint8_t length = 0;
    std::uint8_t head = 0;
    std::uint8_t granted = 0;
    std::uint8_t failed = 0;
    std::uint64_t started = 0;
    std::uint64_t next_at = 0;
    std::uint8_t layout = 0;
    std::uint8_t weapon_layout = 0;
    std::uint8_t item_layout = 0;
    std::uint8_t tries = 0;
};

}