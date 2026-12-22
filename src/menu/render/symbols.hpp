#pragma once

#include "drawing.hpp"
#include "menu/menu.hpp"

namespace veyron::ui {

enum class Button : std::uint8_t { select, back, pin };

inline constexpr float tool_note_height = 40;
void tool_note(const Drawing& draw, const Menu& menu, const Row& row, float y) noexcept;
void row_icon(const Drawing& draw, Icon icon, float x, float y, Color color) noexcept;
void chevron(const Drawing& draw, float x, float y, int side, Color color) noexcept;
void switch_mark(const Drawing& draw, float x, float y, bool on, bool selected) noexcept;
void face_button(const Drawing& draw, Prompts prompts, Button button, float x, float y) noexcept;
void pin_mark(const Drawing& draw, float x, float y) noexcept;
void keycap(const Drawing& draw, std::string_view key, float x, float y, float w) noexcept;

}
