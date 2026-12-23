#pragma once

#include <vise.hpp>

#include <cstdint>

// FasterMP (the sixm mod) keeps live entities in its own pools instead of the
// official player slots, and it registers no natives that report connection
// state, so nothing about it is visible through the VISE host. This module
// finds the game title's code by the same build-specific signatures sixm's own
// pool walker uses, then reads its ped pool directly. That turns remote-player
// stand-in peds into NativeHandles the menu can teleport to, aim at and draw.
namespace fast::online::pools {

// True when a FasterMP module is loaded: any module whose name starts with
// "sixm" (sixm.dll, sixm_host.dll and similar variants).
bool fastermp_loaded() noexcept;

// Walks the FasterMP ped pool and copies up to `capacity` entity GUIDs into
// `out`. `found` receives the number of occupied slots seen, which can exceed
// `capacity`. Returns false when the title is missing or the pool layout does
// not match this build; callers treat that as "no puppets", never as an error.
bool ped_guids(vise::NativeHandle* out, unsigned capacity, unsigned& found) noexcept;

// Test seams. Null in production; tests swap these in to feed fake titles and
// pool contents without a running game.
struct TestSeams {
    bool (*loaded)() noexcept = nullptr;
    bool (*walk)(vise::NativeHandle* out, unsigned capacity, unsigned&) noexcept = nullptr;
};
extern TestSeams seams;

}