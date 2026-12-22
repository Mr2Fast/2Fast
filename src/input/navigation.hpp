#pragma once

#include <cstdint>

namespace veyron {

enum class Action { none, up, down, left, right, select, back, pin };
enum class Prompts : std::uint8_t { keyboard, xbox, playstation, nintendo };

struct Gamepad {
    std::uint64_t id = 0;
    Prompts prompts = Prompts::xbox;
    int x = 0;
    int y = 0;
    bool select = false;
    bool back = false;
    bool pin = false;
};

class Navigation {
public:
    Action poll(Gamepad pad, std::uint64_t now) noexcept;

private:
    Gamepad previous{};
    Action held = Action::none;
    std::uint64_t repeat_at = 0;
    bool wait_for_center = false;
};

}
