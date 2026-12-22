#include "input/gamepad.hpp"
#include "dualsense_reader.hpp"
#include "platform/platform.hpp"

#include <windows.h>
#include <Xinput.h>

#include <bit>
#include <string_view>

namespace veyron {
namespace {

DualSenseReader dualsense;

void apply_dpad(Gamepad& pad, bool up, bool down, bool left, bool right) noexcept
{
    if (up || down || left || right) {
        pad.x = (right - left) * 32767;
        pad.y = (down - up) * 32767;
    }
}

struct SDL_Gamepad;
enum Button { south = 0, east = 1, west = 2, dpad_up = 11, dpad_down, dpad_left, dpad_right };
enum Label { label_b = 2, label_cross = 5 };

struct SdlApi {
    HMODULE module;

    template<class T>
    T resolve(const char* name) const noexcept
    {
        return std::bit_cast<T>(GetProcAddress(module, name));
    }

    void (*lock)() = resolve<decltype(lock)>("SDL_LockJoysticks");
    void (*unlock)() = resolve<decltype(unlock)>("SDL_UnlockJoysticks");
    std::uint32_t* (*list)(int*) = resolve<decltype(list)>("SDL_GetGamepads");
    void (*release)(void*) = resolve<decltype(release)>("SDL_free");
    SDL_Gamepad* (*find)(std::uint32_t) = resolve<decltype(find)>("SDL_GetGamepadFromID");
    const char* (*name)(std::uint32_t) = resolve<decltype(name)>("SDL_GetJoystickNameForID");
    bool (*button)(SDL_Gamepad*, int) = resolve<decltype(button)>("SDL_GetGamepadButton");
    int (*label)(SDL_Gamepad*, int) = resolve<decltype(label)>("SDL_GetGamepadButtonLabel");

    std::uint32_t active = 0;
    std::uint64_t retry_at = 0;

    Gamepad read(std::uint64_t now) noexcept
    {
        if (now < retry_at || !lock || !unlock || !list || !release || !find || !name || !button)
            return {};

        Gamepad pad;
        lock();
        auto* device = active ? find(active) : nullptr;
        if (!device) {
            active = 0;
            int count = 0;
            auto* ids = list(&count);
            for (int i = 0; ids && i < count; ++i) {
                const auto* device_name = name(ids[i]);
                if (device_name && std::string_view(device_name) == "VISE Virtual Controller")
                    continue;
                device = find(ids[i]);
                if (device) {
                    active = ids[i];
                    break;
                }
            }
            release(ids);
        }
        if (device) {
            pad.id = active;
            pad.select = button(device, south);
            pad.back = button(device, east);
            pad.pin = button(device, west);
            apply_dpad(pad, button(device, dpad_up), button(device, dpad_down),
                       button(device, dpad_left), button(device, dpad_right));
            if (label) {
                switch (label(device, south)) {
                case label_cross: pad.prompts = Prompts::playstation; break;
                case label_b: pad.prompts = Prompts::nintendo; break;
                }
            }
        } else {
            retry_at = now + 500;
        }
        unlock();
        return pad;
    }
};

Gamepad read_xinput() noexcept
{
    static std::uint64_t retry_at[XUSER_MAX_COUNT]{};
    const auto now = now_ms();
    for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
        if (now < retry_at[i])
            continue;
        XINPUT_STATE state{};
        if (XInputGetState(i, &state) != ERROR_SUCCESS) {
            retry_at[i] = now + 750;
            continue;
        }
        const auto& input = state.Gamepad;
        Gamepad pad;
        pad.id = (1ULL << 32) + i;
        pad.select = (input.wButtons & XINPUT_GAMEPAD_A) != 0;
        pad.back = (input.wButtons & XINPUT_GAMEPAD_B) != 0;
        pad.pin = (input.wButtons & XINPUT_GAMEPAD_X) != 0;
        apply_dpad(pad, input.wButtons & XINPUT_GAMEPAD_DPAD_UP, input.wButtons & XINPUT_GAMEPAD_DPAD_DOWN,
                   input.wButtons & XINPUT_GAMEPAD_DPAD_LEFT, input.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT);
        return pad;
    }
    return {};
}

}

Gamepad read_gamepad() noexcept
{
    const auto now = now_ms();
    if (auto pad = dualsense.poll(now); pad.id)
        return pad;
    if (auto module = GetModuleHandleW(L"SDL3.dll")) {
        static SdlApi sdl{module};
        if (sdl.module != module)
            sdl = SdlApi{module};
        if (auto pad = sdl.read(now); pad.id)
            return pad;
    }
    return read_xinput();
}

void release_gamepad() noexcept
{
    dualsense.close();
}

}
