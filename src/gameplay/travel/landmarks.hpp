#pragma once

#include <array>
#include <string_view>

namespace veyron {

struct Landmark {
    std::string_view name;
    float x;
    float y;
    float fallback_z;
};

inline constexpr std::array<Landmark, 18> landmarks{{
    {"Vice City Coast", -1102.213f, 789.837f, 5.5f},
    {"Eastern Metro", -488.0f, 1252.0f, 6.5f},
    {"Urban Overpass", -1335.05f, 628.4f, 28.0f},
    {"Vice City North", -1056.0f, 1340.0f, 6.5f},
    {"Vice City South", -1745.37f, -1799.07f, 6.0f},
    {"East Bay", 123.02f, -1631.72f, 15.0f},
    {"Downtown Tower", -16.9f, -905.0f, 185.0f},
    {"West Central", -3864.0f, 761.0f, 6.5f},
    {"Vice Keys", -2275.58f, -5708.98f, 4.33f},
    {"Vice Keys North", -2307.0f, -5498.0f, 10.0f},
    {"Keys Waterfront", -998.343f, -5725.017f, 4.0f},
    {"South Coast", -3066.57f, -3686.25f, 2.28f},
    {"Southern Beach", -2990.5f, -4120.8f, 4.0f},
    {"Grassrivers", -4495.0f, -3739.0f, 6.5f},
    {"Ambrosia", -3028.18f, 3960.15f, 30.0f},
    {"NW Highlands", -5366.2f, 3482.3f, 68.0f},
    {"Port Gellhorn", -6373.7f, 3844.0f, 17.5f},
    {"Mount Kalaga", -2868.0f, 6081.0f, 156.0f},
}};

}
