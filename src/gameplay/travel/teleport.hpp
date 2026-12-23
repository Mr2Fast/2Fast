#pragma once

#include "gameplay/result.hpp"

#include <vise_game.hpp>

#include <optional>

namespace fast {

class Teleport {
public:
    ToolResult to_waypoint(vise::Host host, vise::NativeHandle ped, std::uint64_t now) noexcept;
    ToolResult to_landmark(vise::Host host, vise::NativeHandle ped, int index, std::uint64_t now) noexcept;
    ToolResult undo(vise::Host host, vise::NativeHandle ped, std::uint64_t now) noexcept;
    ToolResult to_player(vise::Host host, vise::NativeHandle ped, int index, std::uint64_t now) noexcept;
    // Teleports to a player whose entity handle is already known (FasterMP
    // stand-ins have no official player slot to look up).
    ToolResult to_player_at(vise::Host host, vise::NativeHandle ped, vise::NativeHandle target,
                            std::uint64_t now) noexcept;
    ToolResult update(vise::Host host, std::uint64_t now) noexcept;
    void cancel(vise::Host host) noexcept;
    bool pending() const noexcept { return target.valid(); }
    bool can_undo() const noexcept { return back.has_value(); }
    unsigned progress() const noexcept { return percent; }

private:
    struct Spot {
        vise::Vec3 position;
        float heading = 0;
    };

    ToolResult start(vise::Host host, vise::NativeHandle ped, vise::Vec3 destination,
                     std::optional<float> fallback_z, std::optional<float> heading, bool find_ground,
                     std::uint64_t now) noexcept;
    std::optional<float> landing(vise::game::NativeInvoker game, std::uint64_t elapsed) const noexcept;
    void finish(vise::Host host) noexcept;

    vise::NativeHandle target{};
    bool in_vehicle = false;
    bool ground = true;
    bool placed = false;
    vise::Vec3 goal{};
    std::optional<float> fallback;
    float facing = 0;
    Spot origin{};
    std::optional<Spot> back;
    std::uint64_t started = 0;
    std::uint64_t placed_at = 0;
    unsigned percent = 0;
};

}
