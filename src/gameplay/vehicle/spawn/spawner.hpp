#pragma once

#include "gameplay/result.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"
#include "placement.hpp"

#include <vise.hpp>

#include <cstdint>

namespace veyron {

class Spawner {
public:
    static constexpr std::uint64_t load_timeout = 5000;
    static constexpr std::uint64_t queue_timeout = 2000;
    static constexpr std::uint64_t find_timeout = 3000;
    static constexpr std::uint64_t seat_timeout = 2000;
    static constexpr std::uint64_t release_delay = 3000;
    static constexpr std::uint32_t tracker_slot = 0x8C570222;

    ToolResult request(vise::Host host, std::uint16_t vehicle, std::uint8_t options, std::uint64_t now) noexcept;
    ToolResult update(vise::Host host, std::uint64_t now) noexcept;

    bool busy() const noexcept { return phase != Phase::idle && phase != Phase::releasing; }
    unsigned progress() const noexcept;
    std::uint16_t vehicle() const noexcept { return current; }
    vise::NativeHandle last() const noexcept { return previous; }

private:
    enum class Phase : std::uint8_t { idle, loading, queueing, finding, seating, releasing };

    bool resolve(vise::Host host) noexcept;
    ToolResult fail(vise::Host host, ToolResult result) noexcept;
    ToolResult finish(vise::Host host, vise::NativeHandle player, std::uint64_t now) noexcept;
    void prepare(vise::Host host, vise::NativeHandle car) noexcept;
    void retire_previous(vise::Host host, vise::NativeHandle player) noexcept;
    void release_model(vise::Host host) noexcept;
    vise::NativeHandle closest(vise::Host host) noexcept;

    Phase phase = Phase::idle;
    std::uint64_t create_native = 0;
    std::uint16_t current = catalog::no_vehicle;
    std::uint64_t model = 0;
    std::uint8_t options = 0;
    Placement placement{};
    vise::NativeHandle ped{};
    vise::NativeHandle existing{};
    vise::NativeHandle spawned{};
    vise::NativeHandle previous{};
    std::uint64_t started = 0;
    std::uint64_t release_at = 0;
};

}
