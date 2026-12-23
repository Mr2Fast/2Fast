#pragma once

#include <vise_game.hpp>
#include <vise_natives.hpp>
#include <compat/vicehook/main.h>

#include <array>
#include <cstdint>
#include <span>

namespace fast {

enum class Capture : std::uint8_t { menu, car_list, typing };

inline constexpr std::array<int, 7> menu_keys = {VK_INSERT, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK};
inline constexpr int pin_key = 'F';

struct MenuButtons {
    decltype(&blockGameInput) block_input = nullptr;
    decltype(&blockGameKey) block_key = nullptr;

    // Blocks the currently-bound menu keys so the game does not also react to
    // them. keys is the live binding list (open, up, down, left, right, select,
    // back, pin); the first seven are always blocked, pin only on car lists.
    void capture(Capture mode, std::span<const std::uint8_t> keys) const noexcept
    {
        if (block_input)
            block_input(mode == Capture::typing ? VH_BLOCK_PAD_NAV | VH_BLOCK_KEYBOARD : VH_BLOCK_PAD_NAV);
        if (!block_key)
            return;
        const std::size_t always = keys.size() < 7 ? keys.size() : 7;
        for (std::size_t i = 0; i < always; ++i)
            block_key(keys[i]);
        if (mode == Capture::car_list && keys.size() > 7)
            block_key(keys[7]);
        if (mode != Capture::typing)
            return;
        for (int key = '0'; key <= '9'; ++key)
            block_key(key);
        for (int key = 'A'; key <= 'Z'; ++key)
            block_key(key);
        for (const int key : {VK_SPACE, VK_OEM_7, VK_OEM_MINUS})
            block_key(key);
    }
};

MenuButtons menu_buttons() noexcept;

inline vise_status_t disable_actions(vise::Host host, std::span<const std::uint32_t> actions) noexcept
{
    for (const int group : {0, 2}) {
        for (const auto action : actions) {
            vise::NativeCall call;
            call.push_i32(group);
            call.push_u32(action);
            call.push_bool(true);
            const auto result = host.invoke_native(vise::natives::PAD::DISABLE_CONTROL_ACTION, &call.ctx);
            if (result != VISE_OK)
                return result;
        }
    }
    return VISE_OK;
}

inline vise_status_t suppress_menu_actions(vise::Host host, bool car_list = false) noexcept
{
    static constexpr auto actions = [] {
        constexpr std::string_view names[] = {
            "INPUT_PHONE", "INPUT_HUD_SPECIAL", "INPUT_VEH_RADIO_WHEEL", "INPUT_RADIO_WHEEL",
            "INPUT_DETONATE", "INPUT_SCOPED_DETONATE", "INPUT_CONTEXT",
            "INPUT_JUMP", "INPUT_DUCK", "INPUT_VEH_HANDBRAKE", "INPUT_VEH_CIN_CAM",
            "INPUT_GAME_MENU_UP", "INPUT_GAME_MENU_DOWN", "INPUT_GAME_MENU_LEFT", "INPUT_GAME_MENU_RIGHT",
            "INPUT_GAME_MENU_ACCEPT", "INPUT_GAME_MENU_CANCEL", "INPUT_FRONTEND_ACCEPT", "INPUT_FRONTEND_CANCEL",
            "INPUT_FRONTEND_UP", "INPUT_FRONTEND_DOWN", "INPUT_FRONTEND_LEFT", "INPUT_FRONTEND_RIGHT",
            "INPUT_CELLPHONE_UP", "INPUT_CELLPHONE_DOWN", "INPUT_CELLPHONE_LEFT", "INPUT_CELLPHONE_RIGHT",
            "INPUT_CELLPHONE_CANCEL", "INPUT_CELLPHONE_SELECT"
        };
        std::array<std::uint32_t, std::size(names)> hashes{};
        for (std::size_t i = 0; i < hashes.size(); ++i)
            hashes[i] = vise::game::joaat32(names[i]);
        return hashes;
    }();
    static constexpr std::array<std::uint32_t, 3> melee = {
        vise::game::joaat32("INPUT_MELEE_ATTACK_LIGHT"), vise::game::joaat32("INPUT_MELEE_ATTACK_HEAVY"),
        vise::game::joaat32("INPUT_MELEE_ATTACK_ALTERNATE")
    };

    if (const auto result = disable_actions(host, actions); result != VISE_OK || !car_list)
        return result;
    return disable_actions(host, melee);
}

}
