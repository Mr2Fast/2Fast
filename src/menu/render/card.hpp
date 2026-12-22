#pragma once

#include "drawing.hpp"
#include "gameplay/vehicle/catalog/vehicles.hpp"
#include "preview/canvas.hpp"

namespace veyron::ui {

inline constexpr float card_gap = 12;
inline constexpr float card_header = 44;
inline constexpr float card_line = 2;
inline constexpr float card_photo = width / 2;
inline constexpr float card_height = card_header + card_line + card_photo;

void car_card(const Drawing& d, const catalog::Vehicle& car, const preview::Photo& photo, float alpha) noexcept;

}
