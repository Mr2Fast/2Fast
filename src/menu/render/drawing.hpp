#pragma once

#include "color.hpp"
#include "text/typesetter.hpp"

#include <vise.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace veyron::ui {

struct Point { float x, y; };

struct Drawing {
    const vise_draw_api_v1& api;
    float x, y, scale;
    Typesetter* type = nullptr;
    bool snap = false;

    struct Area { float x, y, w, h; };

    Area area(float left, float top, float w, float h, bool square) const noexcept
    {
        const float l = x + left * scale;
        const float t = y + top * scale;
        if (!snap || !square)
            return {l, t, w * scale, h * scale};
        const float sl = std::round(l);
        const float st = std::round(t);
        const float sw = w > 0 ? std::max(1.f, std::round(l + w * scale) - sl) : 0.f;
        const float sh = h > 0 ? std::max(1.f, std::round(t + h * scale) - st) : 0.f;
        return {sl, st, sw, sh};
    }

    void rect(float left, float top, float w, float h, Color c, float radius = 0) const noexcept
    {
        const Area a = area(left, top, w, h, radius == 0);
        api.draw_rect(api.ctx, a.x, a.y, a.w, a.h, c.r, c.g, c.b, c.a, radius * scale);
    }

    void frame(float left, float top, float w, float h, Color c) const noexcept
    {
        rect(left, top, w, 1, c);
        rect(left, top + h - 1, w, 1, c);
        rect(left, top + 1, 1, h - 2, c);
        rect(left + w - 1, top + 1, 1, h - 2, c);
    }

    void gradient(float left, float top, float w, float h, Color a, Color b, bool vertical = false) const noexcept
    {
        if (!api.draw_rect_gradient) {
            rect(left, top, w, h, a.alpha((a.a + b.a) / 2));
            return;
        }
        const Area box = area(left, top, w, h, true);
        api.draw_rect_gradient(api.ctx, box.x, box.y, box.w, box.h, a.r, a.g, a.b, a.a, b.r, b.g, b.b, b.a,
                               vertical ? VISE_GRADIENT_VERTICAL : VISE_GRADIENT_HORIZONTAL);
    }

    void line(float ax, float ay, float bx, float by, Color c, float width = 2) const noexcept
    {
        api.draw_line(api.ctx, x + ax * scale, y + ay * scale, x + bx * scale, y + by * scale,
                      c.r, c.g, c.b, c.a, width * scale);
    }

    void path(std::initializer_list<Point> points, Color c, float width = 2) const noexcept
    {
        if (points.size() < 2)
            return;
        Point previous = *points.begin();
        for (auto p = points.begin() + 1; p != points.end(); ++p) {
            line(previous.x, previous.y, p->x, p->y, c, width);
            if (p + 1 != points.end())
                circle(p->x, p->y, width / 2, c);
            previous = *p;
        }
    }

    void circle(float cx, float cy, float radius, Color c) const noexcept
    {
        rect(cx - radius, cy - radius, 2 * radius, 2 * radius, c, radius);
    }

    void arc(float cx, float cy, float radius, float from, float to, Color c, float weight = 2,
             int pieces = 0) const noexcept
    {
        const int segments = pieces ? pieces : radius > 5 ? 20 : 10;
        const float step = (to - from) / segments;
        const float overlap = (0.25f * weight + 0.6f) / (radius * step);
        const float cosine = std::cos(step), sine = std::sin(step);
        float px = radius * std::cos(from);
        float py = radius * std::sin(from);
        for (int i = 0; i < segments; ++i) {
            const float nx = px * cosine - py * sine;
            const float ny = py * cosine + px * sine;
            const float dx = (nx - px) * overlap;
            const float dy = (ny - py) * overlap;
            line(cx + px - dx, cy + py - dy, cx + nx + dx, cy + ny + dy, c, weight);
            px = nx;
            py = ny;
        }
    }

    float measure(std::string_view label, float size, Face face = Face::label) const noexcept
    {
        const float pixels = std::max(1.f, std::round(size * scale));
        if (type) {
            const float advance = type->advance(api, label, face, static_cast<int>(pixels));
            if (advance >= 0)
                return advance / scale;
        }
        return size * 0.56f * static_cast<float>(label.size());
    }

    void text(std::string_view label, float left, float middle, float size, Color c,
              int align = VISE_TEXT_ALIGN_LEFT, Face face = Face::label) const noexcept
    {
        const float pixels = std::max(1.f, std::round(size * scale));
        const float at = x + left * scale;
        const float center = y + middle * scale;
        if (type && type->draw(api, label, face, static_cast<int>(pixels), at, center, align, c))
            return;
        const int weight = face == Face::body    ? VISE_TEXT_WEIGHT_REGULAR
                           : face == Face::label ? VISE_TEXT_WEIGHT_SEMIBOLD
                                                 : VISE_TEXT_WEIGHT_BOLD;
        api.draw_text_px(api.ctx, std::round(at), std::round(center - pixels / 2), vise::view(label), pixels,
                         weight, c.r, c.g, c.b, c.a, align);
    }
};

inline constexpr float width = 384;
inline constexpr float header_height = 88;
inline constexpr float list_top = 136;
inline constexpr float row_height = 48;

}
