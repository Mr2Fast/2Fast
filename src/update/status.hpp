#pragma once

#include "version.hpp"

#include <array>
#include <cstdint>

namespace veyron::update {

enum class Stage : std::uint8_t { off, checking, current, available, downloading, installed };
enum class Problem : std::uint8_t { none, cancelled, network, damaged, blocked };

struct Status {
    Stage stage = Stage::off;
    Problem problem = Problem::none;
    std::uint8_t progress = 0;
    Version latest{};
    std::array<char, 24> title{};
    std::array<char, 16> version{};
    std::array<char, 24> current{};
    std::array<char, 48> notes{};
    std::uint32_t serial = 0;

    bool known() const noexcept
    {
        return stage == Stage::available || stage == Stage::downloading || stage == Stage::installed;
    }
    bool operator==(const Status&) const = default;
};

}
