#include "input/dualsense.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

using namespace veyron;

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

int main()
{
    std::array<std::uint8_t, 64> usb{0x01, 128, 128, 128, 128, 0x40, 0, 0, 0x08};
    const auto centered = decode_dualsense(usb);
    CHECK(centered.id && centered.prompts == Prompts::playstation);
    CHECK(!centered.select && !centered.back && !centered.x && !centered.y);
    Navigation nav;
    CHECK(nav.poll(centered, 0) == Action::none);
    usb[8] = 0x28;
    CHECK(nav.poll(decode_dualsense(usb), 16) == Action::select);
    CHECK(nav.poll(decode_dualsense(usb), 32) == Action::none);
    usb[8] = 0x48;
    CHECK(nav.poll(decode_dualsense(usb), 48) == Action::back);
    usb[8] = 0;
    CHECK(nav.poll(decode_dualsense(usb), 64) == Action::up);
    usb[8] = 2;
    CHECK(nav.poll(decode_dualsense(usb), 80) == Action::right);
    usb[8] = 4;
    CHECK(nav.poll(decode_dualsense(usb), 96) == Action::down);
    usb[8] = 6;
    CHECK(nav.poll(decode_dualsense(usb), 112) == Action::left);

    std::array<std::uint8_t, 78> bluetooth{0x31, 0xA0, 128, 255, 128, 128, 0, 0, 0, 0x28};
    auto pad = decode_dualsense(bluetooth);
    CHECK(pad.select && !pad.back && !pad.x && !pad.y);
    bluetooth[9] = 0x46;
    pad = decode_dualsense(bluetooth);
    CHECK(!pad.select && pad.back && pad.x < -30000 && !pad.y);

    const std::array<std::uint8_t, 10> basic{1, 0, 128, 128, 128, 0x28, 0, 0, 0x48, 0};
    pad = decode_dualsense(basic);
    CHECK(pad.select && !pad.back && !pad.x && !pad.y);
    usb[1] = 255;
    usb[2] = 0;
    usb[8] = 8;
    CHECK(nav.poll(decode_dualsense(usb), 550) == Action::none);
    bluetooth.fill(0);
    std::copy(basic.begin(), basic.end(), bluetooth.begin());
    CHECK(decode_dualsense(bluetooth).select);
    CHECK(!decode_dualsense({}).id);
    CHECK(!decode_dualsense(std::span(usb).first(7)).id);
    bluetooth[0] = 0x31;
    CHECK(!decode_dualsense(std::span(bluetooth).first(10)).id);
    usb[0] = 0x02;
    CHECK(!decode_dualsense(usb).id);
}
