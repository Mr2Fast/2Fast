#pragma once

#include "gameplay/esp/options.hpp"
#include "gameplay/online/players.hpp"

#include <vise.hpp>
#include <vise_game.hpp>

namespace fast::ui {

// Draws the ESP overlay for the current online roster. Called from the HUD
// callback every frame, independently of the menu panel. Returns immediately
// when ESP is off, the player is not signed in, or the camera is unavailable.
void esp_overlay(const vise_draw_api_v1& api, vise::Host host, const esp::Options& options,
                 const online::State& players) noexcept;

}