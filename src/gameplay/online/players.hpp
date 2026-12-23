#pragma once

#include <array>
#include <cstdint>

#include <vise.hpp>
#include <vise_game.hpp>

namespace fast::online {

// FasterMP has no string-return natives, so players are identified by index
// and position only. We keep a small, fixed snapshot for the menu to render.
// Under FasterMP the official player slots stay empty; remote players appear
// as stand-in peds in FasterMP's own entity pool, which pools.cpp reads
// directly. Both sources are merged into one list, nearest first.
inline constexpr unsigned max_players = 12;

struct State {
    bool checked = false;
    bool signed_in = false;
    // True when the official signed-online native reports a session, even with
    // no players enumerated yet.
    bool official_online = false;
    // True when a FasterMP (sixm) module is loaded. FasterMP keeps its own
    // netcode, so this is the only reliable proof of a session it offers.
    bool fastermp = false;
    unsigned count = 0;
    // Diagnostics surfaced by the plugin's probe log. diag_signed is -1 when
    // the signed-online native call failed, else its 0/1 return value;
    // diag_valid counts official network slots that reported valid; diag_pool
    // counts peds seen in the FasterMP pool; diag_puppets counts those that
    // passed the player filter.
    int diag_signed = -1;
    int diag_valid = 0;
    int diag_pool = 0;
    int diag_puppets = 0;
    // Per entry: official slot index (0 for FasterMP stand-ins), world position
    // and entity handle. puppets[i] marks a FasterMP stand-in with no slot.
    std::array<std::uint8_t, max_players> indices{};
    std::array<std::array<float, 3>, max_players> positions{};
    std::array<vise::NativeHandle, max_players> peds{};
    std::array<bool, max_players> puppets{};
    // Local ped position, used for distance ordering and menu display.
    vise::Vec3 local{};
};

// Marks this script safe for network play so FasterMP allows our natives.
bool mark_safe(vise::game::NativeInvoker game) noexcept;

// Refreshes the player snapshot from the current online session.
void poll(vise::game::NativeInvoker game, State& state) noexcept;

}