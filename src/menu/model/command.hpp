#pragma once

#include "gameplay/result.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"

#include <cstdint>

namespace veyron {

struct Command {
    enum class Kind : std::uint8_t { none, close, tool, spawn, update, cancel_update };

    Kind kind = Kind::none;
    Tool tool = Tool::none;
    int choice = 0;
    std::uint16_t vehicle = catalog::no_vehicle;
};

}
