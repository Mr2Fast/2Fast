#pragma once

#include "options.hpp"
#include "gameplay/online/players.hpp"

#include <vise.hpp>
#include <vise_game.hpp>

namespace fast {

// Continuous aim assist: every tick it picks a lock-on candidate from the
// nearest ped and the online player roster, gates it by the crosshair cone and
// line of sight, then steers the gameplay camera onto it using verified GTA VI
// 1.0.2.1 natives. It is driven from the plugin tick and reads its configuration
// from aim::Options.
class Aimbot {
public:
    void update(vise::Host host, const aim::Options& options, const online::State& players,
                std::uint64_t now) noexcept;
    [[nodiscard]] bool locked() const noexcept { return has_target; }

private:
    float heading = 0.f;
    float pitch = 0.f;
    bool have = false;
    bool has_target = false;
};

}