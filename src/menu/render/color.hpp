#pragma once

namespace veyron::ui {

struct Color {
    float r, g, b, a = 1.f;
    Color alpha(float value) const noexcept { return {r, g, b, value}; }
};

inline constexpr Color white{0.985f, 0.975f, 0.985f};
inline constexpr Color pink{1.f, 0.463f, 0.667f};
inline constexpr Color ink{0.12f, 0.12f, 0.18f};
inline constexpr Color muted{0.85f, 0.83f, 0.87f};

}
