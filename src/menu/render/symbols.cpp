#include "symbols.hpp"

namespace veyron::ui {

void chevron(const Drawing& d, float x, float y, int side, Color color) noexcept
{
    const auto offset = 2.8f * side;
    d.path({{x - offset, y - 6}, {x + offset, y}, {x - offset, y + 6}}, color, 2.2f);
}

void switch_mark(const Drawing& d, float x, float y, bool on, bool selected) noexcept
{
    const auto base = selected ? ink : white;
    if (on) {
        d.rect(x - 17, y - 9, 34, 18, pink);
        d.rect(x + 2, y - 6, 12, 12, white);
        return;
    }
    d.rect(x - 17, y - 9, 34, 18, base.alpha(0.15f));
    d.frame(x - 17, y - 9, 34, 18, base.alpha(0.38f));
    d.rect(x - 14, y - 6, 12, 12, base.alpha(0.8f));
}

static constexpr float weight = 1.9f;
static constexpr float pi = 3.14159265f;

static void ring(const Drawing& d, float x, float y, float radius, Color c) noexcept
{
    d.arc(x, y, radius, 0, 2 * pi + 0.05f, c, weight);
}

static void box(const Drawing& d, float left, float top, float w, float h, float r, Color c) noexcept
{
    const float right = left + w;
    const float bottom = top + h;
    d.line(left + r, top, right - r, top, c, weight);
    d.line(left + r, bottom, right - r, bottom, c, weight);
    d.line(left, top + r, left, bottom - r, c, weight);
    d.line(right, top + r, right, bottom - r, c, weight);
    const int pieces = r > 4 ? 5 : 3;
    d.arc(left + r, top + r, r, pi, 1.5f * pi, c, weight, pieces);
    d.arc(right - r, top + r, r, 1.5f * pi, 2 * pi, c, weight, pieces);
    d.arc(right - r, bottom - r, r, 0, 0.5f * pi, c, weight, pieces);
    d.arc(left + r, bottom - r, r, 0.5f * pi, pi, c, weight, pieces);
}

static void arrowhead(const Drawing& d, float x, float y, float direction, Color c) noexcept
{
    constexpr float size = 4.2f, spread = 0.62f;
    d.path({{x - size * std::cos(direction - spread), y - size * std::sin(direction - spread)},
            {x, y},
            {x - size * std::cos(direction + spread), y - size * std::sin(direction + spread)}}, c, weight);
}

static void turning_arrow(const Drawing& d, float radius, float from, float to, bool clockwise, Color c) noexcept
{
    d.arc(0, 0, radius, from, to, c, weight);
    const float tip = clockwise ? to : from;
    arrowhead(d, radius * std::cos(tip), radius * std::sin(tip), clockwise ? tip + pi / 2 : tip - pi / 2, c);
}

static void star(const Drawing& d, Color c) noexcept
{
    Point points[11];
    for (int i = 0; i < 10; ++i) {
        const float radius = i % 2 ? 4.3f : 10.f;
        const float angle = -pi / 2 + i * pi / 5;
        points[i] = {radius * std::cos(angle), 0.9f + radius * std::sin(angle)};
    }
    points[10] = points[0];
    for (int i = 0; i < 10; ++i) {
        d.line(points[i].x, points[i].y, points[i + 1].x, points[i + 1].y, c, weight);
        d.circle(points[i].x, points[i].y, weight / 2, c);
    }
}

static void globe(const Drawing& d, Color c) noexcept
{
    ring(d, 0, 0, 9.5f, c);
    d.line(-9.5f, 0, 9.5f, 0, c, weight);
    constexpr int segments = 18;
    for (int i = 0; i < segments; ++i) {
        const float a = 2 * pi * i / segments;
        const float b = 2 * pi * (i + 1) / segments;
        d.line(4.2f * std::cos(a), 9.5f * std::sin(a), 4.2f * std::cos(b), 9.5f * std::sin(b), c, weight);
    }
}

static void sliders(const Drawing& d, Color c) noexcept
{
    constexpr float knobs[] = {-3.5f, 4.f, -5.5f};
    for (int i = 0; i < 3; ++i) {
        const float y = -6.5f + 6.5f * i;
        d.line(-10, y, knobs[i] - 3.4f, y, c, weight);
        d.circle(knobs[i], y, 2.4f, c);
        d.line(knobs[i] + 3.4f, y, 10, y, c, weight);
    }
}

void row_icon(const Drawing& draw, Icon icon, float x, float y, Color c) noexcept
{
    auto d = draw;
    d.x += x * d.scale;
    d.y += y * d.scale;
    switch (icon) {
    case Icon::person:
        ring(d, 0, -4.5f, 4.2f, c);
        d.arc(0, 10.5f, 8.2f, pi, 2 * pi, c, weight);
        break;
    case Icon::car:
        box(d, -10, -1.5f, 20, 7.5f, 2.5f, c);
        d.path({{-6.8f, -1.5f}, {-4.8f, -7.5f}, {4.8f, -7.5f}, {6.8f, -1.5f}}, c, weight);
        d.circle(-5.5f, 2.3f, 1.4f, c);
        d.circle(5.5f, 2.3f, 1.4f, c);
        d.rect(-8.5f, 6, 3.4f, 3.2f, c, 1);
        d.rect(5.1f, 6, 3.4f, 3.2f, c, 1);
        break;
    case Icon::globe:
        globe(d, c);
        break;
    case Icon::sliders:
        sliders(d, c);
        break;
    case Icon::pad:
        box(d, -11, -6.5f, 22, 13.5f, 6.5f, c);
        d.line(-8, 0.5f, -3, 0.5f, c, weight);
        d.line(-5.5f, -2, -5.5f, 3, c, weight);
        d.circle(4.f, -0.8f, 1.45f, c);
        d.circle(7.2f, 2.2f, 1.45f, c);
        break;
    case Icon::exit:
        d.path({{1, -9}, {-6, -9}, {-8.5f, -6.5f}, {-8.5f, 6.5f}, {-6, 9}, {1, 9}}, c, weight);
        d.line(-3, 0, 9.5f, 0, c, weight);
        arrowhead(d, 9.5f, 0, 0, c);
        break;
    case Icon::star:
        star(d, c);
        break;
    case Icon::clock:
        ring(d, 0, 0, 9.5f, c);
        d.path({{0, -5.5f}, {0, 0}, {4, 2.7f}}, c, weight);
        break;
    case Icon::scale:
        d.path({{-9.5f, -4}, {-9.5f, -9.5f}, {-4, -9.5f}}, c, weight);
        d.path({{4, -9.5f}, {9.5f, -9.5f}, {9.5f, -4}}, c, weight);
        d.path({{9.5f, 4}, {9.5f, 9.5f}, {4, 9.5f}}, c, weight);
        d.path({{-4, 9.5f}, {-9.5f, 9.5f}, {-9.5f, 4}}, c, weight);
        box(d, -3.8f, -3.8f, 7.6f, 7.6f, 1.5f, c);
        break;
    case Icon::opacity:
        ring(d, 0, 0, 9.5f, c);
        for (float i = -7.f; i <= 7.f; i += 2.f)
            d.line(0, i, std::sqrt(64.f - i * i), i, c, 1.6f);
        break;
    case Icon::reset:
        turning_arrow(d, 8.5f, -0.62f * pi, pi, false, c);
        break;
    case Icon::shield:
        d.path({{0, -10}, {8, -7}, {8, -1}, {6.6f, 3.8f}, {3.6f, 7.4f}, {0, 10}, {-3.6f, 7.4f},
                {-6.6f, 3.8f}, {-8, -1}, {-8, -7}, {0, -10}}, c, weight);
        break;
    case Icon::bolt:
        d.path({{1.5f, -10}, {-7, 1.5f}, {-0.5f, 1.5f}, {-1.5f, 10}, {7, -1.5f}, {0.5f, -1.5f}, {1.5f, -10}},
               c, weight);
        break;
    case Icon::pin:
        d.arc(0, -2.5f, 7, 0.75f * pi, 2.25f * pi, c, weight);
        d.path({{-4.95f, 2.45f}, {0, 10}, {4.95f, 2.45f}}, c, weight);
        d.circle(0, -2.5f, 2.2f, c);
        break;
    case Icon::flip:
        turning_arrow(d, 8.5f, 1.15f * pi, 1.88f * pi, true, c);
        turning_arrow(d, 8.5f, 0.15f * pi, 0.88f * pi, true, c);
        break;
    case Icon::save:
        box(d, -9, -9, 18, 18, 2.5f, c);
        d.path({{-5, -9}, {-5, -4}, {4, -4}, {4, -9}}, c, weight);
        d.path({{-5.5f, 9}, {-5.5f, 3}, {5.5f, 3}, {5.5f, 9}}, c, weight);
        break;
    case Icon::search:
        ring(d, -2, -2, 6.5f, c);
        d.line(2.8f, 2.8f, 9, 9, c, weight + 0.4f);
        break;
    case Icon::drop:
        d.arc(0, 3.5f, 6.5f, -0.2f, pi + 0.2f, c, weight);
        d.path({{-6.4f, 2.2f}, {0, -10}, {6.4f, 2.2f}}, c, weight);
        break;
    case Icon::trash:
        d.line(-9, -6.5f, 9, -6.5f, c, weight);
        d.path({{-3.5f, -6.5f}, {-3.5f, -9.5f}, {3.5f, -9.5f}, {3.5f, -6.5f}}, c, weight);
        d.path({{-6.5f, -6.5f}, {-5.5f, 9.5f}, {5.5f, 9.5f}, {6.5f, -6.5f}}, c, weight);
        d.line(-2, -2.5f, -2, 5.5f, c, weight);
        d.line(2, -2.5f, 2, 5.5f, c, weight);
        break;
    case Icon::key:
        ring(d, -5, 0, 4.6f, c);
        d.line(-0.4f, 0, 10, 0, c, weight);
        d.line(6.5f, 0, 6.5f, 4.2f, c, weight);
        d.line(9.5f, 0, 9.5f, 3.4f, c, weight);
        break;
    case Icon::download:
        d.line(0, -9.5f, 0, 4, c, weight);
        d.path({{-5, -1}, {0, 4}, {5, -1}}, c, weight);
        d.path({{-9, 3}, {-9, 9}, {9, 9}, {9, 3}}, c, weight);
        break;
    case Icon::skip:
        d.line(-9, 0, 6, 0, c, weight);
        d.path({{1, -5}, {6, 0}, {1, 5}}, c, weight);
        d.line(9.5f, -7, 9.5f, 7, c, weight);
        break;
    case Icon::blank:
        break;
    case Icon::photo:
        box(d, -10, -8, 20, 16, 2.5f, c);
        d.path({{-6.5f, 5}, {-1.5f, -0.5f}, {2, 2.8f}, {4, 1}, {7, 5}}, c, weight);
        d.circle(4.2f, -3.6f, 1.7f, c);
        break;
    }
}

void face_button(const Drawing& d, Prompts device, Button button, float x, float y) noexcept
{
    d.circle(x, y, 12, {0.06f, 0.05f, 0.1f});
    d.circle(x, y, 10.5f, white);
    if (device == Prompts::playstation) {
        if (button == Button::select) {
            d.line(x - 5, y - 5, x + 5, y + 5, ink, 2.8f);
            d.line(x - 5, y + 5, x + 5, y - 5, ink, 2.8f);
        } else if (button == Button::back) {
            d.arc(x, y, 6, 0, 6.29f, ink, 2.5f);
        } else {
            d.frame(x - 5.5f, y - 5.5f, 11, 11, ink);
            d.frame(x - 4.5f, y - 4.5f, 9, 9, ink);
        }
        return;
    }
    std::string_view letter;
    if (button == Button::pin)
        letter = device == Prompts::xbox ? "X" : "Y";
    else
        letter = (device == Prompts::xbox) == (button == Button::select) ? "A" : "B";
    d.text(letter, x, y, 15, ink, VISE_TEXT_ALIGN_CENTER, Face::strong);
}

void pin_mark(const Drawing& draw, float x, float y) noexcept
{
    auto d = draw;
    d.x += x * d.scale;
    d.y += y * d.scale;
    d.scale *= 0.72f;
    star(d, pink);
}

void keycap(const Drawing& d, std::string_view key, float x, float y, float w) noexcept
{
    d.rect(x - w / 2, y - 11, w, 22, white);
    d.text(key, x, y, 13, ink, VISE_TEXT_ALIGN_CENTER, Face::strong);
}

}
