#include "input/gamepad.hpp"
#include "input/dualsense.hpp"

#include <chrono>
#include <cstdio>
#include <thread>

int main()
{
    using namespace std::chrono_literals;
    for (int pass = 1; pass <= 3; ++pass) {
        int consecutive = 0;
        for (int poll = 0; poll < 50 && consecutive < 10; ++poll) {
            const auto pad = veyron::read_gamepad();
            if (pad.id == veyron::dualsense_id && pad.prompts == veyron::Prompts::playstation)
                ++consecutive;
            else
                consecutive = 0;
            std::this_thread::sleep_for(16ms);
        }
        veyron::release_gamepad();
        if (consecutive < 10) {
            std::fprintf(stderr, "No stable DualSense HID input on pass %d\n", pass);
            return 1;
        }
        std::printf("DualSense HID detected and released on pass %d\n", pass);
    }
}
