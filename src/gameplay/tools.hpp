#pragma once

#include <cstdint>

#include <vise.hpp>
#include "dump/dump.hpp"
#include "law/heat.hpp"
#include "online/players.hpp"
#include "result.hpp"
#include "travel/teleport.hpp"

namespace fast {

class Gameplay {
public:
    ToolResult run(vise::Host host, Tool tool, int choice, std::uint64_t now) noexcept;
    ToolResult update(vise::Host host, std::uint64_t now) noexcept;
    bool pending() const noexcept { return player.valid() || travel.pending(); }
    unsigned progress() const noexcept { return travel.pending() ? travel.progress() : heat.progress(); }
    dump::Report dump_result() const noexcept { return dump_report; }
    void cancel(vise::Host host) noexcept
    {
        stop_heat_check();
        travel.cancel(host);
    }
    // Hands over the live online snapshot so player tools can reach FasterMP
    // stand-ins that have no official slot to look up. The menu owns the state
    // and never moves it, so the pointer stays valid for the session's life.
    void online(const fast::online::State* state) noexcept { online_state = state; }

private:
    ToolResult check_wanted(vise::Host host, std::uint64_t now) noexcept;
    ToolResult clear_wanted(vise::Host host, vise::NativeHandle ped, std::uint64_t now) noexcept;
    void stop_heat_check() noexcept
    {
        player = {};
        heat.cancel();
    }
    vise::NativeHandle player{};
    const fast::online::State* online_state = nullptr;
    HeatSearch heat;
    Teleport travel;
    dump::Report dump_report;
    std::uint64_t started = 0;
    std::uint64_t check_at = 0;
    bool had_stars = false;
    bool retried = false;
    // Freezes the in-game clock by re-applying the last set hour every two seconds.
    bool frozen = false;
    int frozen_hour = 12;
    std::uint64_t frozen_at = 0;
};

}
