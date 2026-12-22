#pragma once

#include "options.hpp"

#include <vise.hpp>
#include <vise_game.hpp>

namespace fast {

// Continuous aim assist: every tick it locks the gameplay camera onto the
// nearest valid ped using verified GTA VI 1.0.2.1 natives. It is driven from
// the plugin tick and reads its configuration from aim::Options.
class Aimbot {
public:
    void update(vise::Host host, const aim::Options& options, std::uint64_t now) noexcept;
    [[nodiscard]] bool locked() const noexcept { return has_target; }

private:
    float heading = 0.f;
    float pitch = 0.f;
    bool have = false;
    bool has_target = false;
};

}