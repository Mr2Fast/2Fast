#pragma once

#include <cstdint>

#include <vise.hpp>
#include "law/heat.hpp"
#include "result.hpp"
#include "travel/teleport.hpp"

namespace veyron {

class Gameplay {
public:
    ToolResult run(vise::Host host, Tool tool, int choice, std::uint64_t now) noexcept;
    ToolResult update(vise::Host host, std::uint64_t now) noexcept;
    bool pending() const noexcept { return player.valid() || travel.pending(); }
    unsigned progress() const noexcept { return travel.pending() ? travel.progress() : heat.progress(); }
    void cancel(vise::Host host) noexcept
    {
        stop_heat_check();
        travel.cancel(host);
    }

private:
    ToolResult check_wanted(vise::Host host, std::uint64_t now) noexcept;
    ToolResult clear_wanted(vise::Host host, vise::NativeHandle ped, std::uint64_t now) noexcept;
    void stop_heat_check() noexcept
    {
        player = {};
        heat.cancel();
    }
    vise::NativeHandle player{};
    HeatSearch heat;
    Teleport travel;
    std::uint64_t started = 0;
    std::uint64_t check_at = 0;
    bool had_stars = false;
    bool retried = false;
};

}
