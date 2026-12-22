#include "navigation.hpp"

#include <algorithm>
#include <cstdlib>

namespace veyron {

static Action direction(Gamepad pad, Action held) noexcept
{
    const int threshold = held == Action::none ? 16000 : 10000;
    if (std::max(std::abs(pad.x), std::abs(pad.y)) < threshold)
        return Action::none;
    if (std::abs(pad.x) > std::abs(pad.y))
        return pad.x < 0 ? Action::left : Action::right;
    return pad.y < 0 ? Action::up : Action::down;
}

Action Navigation::poll(Gamepad pad, std::uint64_t now) noexcept
{
    const bool changed = previous.id != pad.id;
    const bool back = pad.back && !previous.back;
    const bool select = pad.select && !previous.select;
    const bool pin = pad.pin && !previous.pin;
    previous = pad;

    if (changed) {
        held = Action::none;
        wait_for_center = direction(pad, held) != Action::none;
        return Action::none;
    }
    if (!pad.id)
        return Action::none;

    auto move = direction(pad, held);
    if (wait_for_center) {
        wait_for_center = move != Action::none;
        move = Action::none;
    }
    if (back || select || pin) {
        held = move;
        repeat_at = now + 350;
        return back ? Action::back : select ? Action::select : Action::pin;
    }
    if (move != held) {
        held = move;
        repeat_at = now + 350;
        return move;
    }
    if (held != Action::none && now >= repeat_at) {
        repeat_at = now + 110;
        return held;
    }
    return Action::none;
}

}
