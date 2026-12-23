#pragma once

#include <cstdint>

#include <vise.hpp>

namespace fast {

enum class Toggle : std::uint8_t { none, god_mode, never_wanted, infinite_stamina, vehicle_god_mode, auto_flip,
    no_ragdoll, infinite_ammo, fast_run, explosive_ammo };

constexpr std::uint16_t bit(Toggle toggle) noexcept
{
    return toggle == Toggle::none ? 0 : static_cast<std::uint16_t>(1u << (static_cast<unsigned>(toggle) - 1));
}

class Toggles {
public:
    void update(vise::Host host, std::uint16_t wanted, std::uint64_t now) noexcept;
    std::uint16_t applied() const noexcept { return active; }

private:
    void update_ped(vise::Host host, vise::NativeHandle current, std::uint16_t wanted) noexcept;
    void update_vehicle(vise::Host host, vise::NativeHandle current, std::uint16_t wanted, std::uint64_t now) noexcept;
    std::uint16_t active = 0;
    std::uint16_t requested = 0;
    vise::NativeHandle ped{};
    vise::NativeHandle vehicle{};
    std::int32_t max_wanted = 0;
    std::uint64_t next = 0;
    std::uint64_t rolled_since = 0;
    bool rolling = false;
};

}
