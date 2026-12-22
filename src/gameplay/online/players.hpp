#pragma once

#include <array>
#include <cstdint>

#include <vise.hpp>
#include <vise_game.hpp>

namespace fast::online {

// FasterMP has no string-return natives, so players are identified by index
// and position only. We keep a small, fixed snapshot for the menu to render.
inline constexpr unsigned max_players = 12;

struct State {
    bool checked = false;
    bool signed_in = false;
    unsigned count = 0;
    // Diagnostics surfaced by the plugin's one-shot probe log. diag_signed is
    // -1 when the signed-online native call failed, else its 0/1 return value;
    // diag_valid counts network player indices that reported valid.
    int diag_signed = -1;
    int diag_valid = 0;
    std::array<std::uint8_t, max_players> indices{};
    std::array<std::array<float, 3>, max_players> positions{};
    std::array<vise::NativeHandle, max_players> peds{};
};

// Marks this script safe for network play so FasterMP allows our natives.
bool mark_safe(vise::game::NativeInvoker game) noexcept;

// Refreshes the player snapshot from the current online session.
void poll(vise::game::NativeInvoker game, State& state) noexcept;

}