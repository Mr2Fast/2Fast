#pragma once

#include "input/dualsense.hpp"

#include <windows.h>

#include <array>

namespace veyron {

class DualSenseReader {
public:
    DualSenseReader() = default;
    DualSenseReader(const DualSenseReader&) = delete;
    DualSenseReader& operator=(const DualSenseReader&) = delete;

    Gamepad poll(std::uint64_t now) noexcept;
    void close() noexcept;

private:
    HANDLE device = INVALID_HANDLE_VALUE;
    OVERLAPPED request{};
    std::array<std::uint8_t, 78> report{};
    Gamepad latest{};
    bool pending = false;
    std::uint64_t last_report = 0;
    std::uint64_t retry_at = 0;
};

}
