#pragma once

#include <vise.hpp>

#include <cmath>

namespace veyron {

struct Placement {
    vise::Vec3 position;
    float heading;
};

inline Placement place_ahead(vise::Vec3 anchor, float heading, bool driving) noexcept
{
    const float distance = driving ? 9.f : 6.f;
    return {{anchor.x - std::sin(heading) * distance, anchor.y + std::cos(heading) * distance, anchor.z + 1.f},
            heading};
}

}
