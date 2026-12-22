#include "banner.hpp"
#include "drawing.hpp"

#include <algorithm>

namespace fast::ui {

namespace {

// Italic lean and corner cuts so the wordmark reads like the VI logo type.
constexpr float slant = 0.20f;
constexpr float cut = 3.f;

void fill(Drawing d, const Point* p, int n, Color c)
{
    float minY = p[0].y, maxY = p[0].y;
    for (int i = 1; i < n; ++i) {
        minY = std::min(minY, p[i].y);
        maxY = std::max(maxY, p[i].y);
    }
    const float step = 0.5f;
    float xs[16];
    for (float y = minY; y < maxY; y += step) {
        int count = 0;
        for (int i = 0; i < n; ++i) {
            const Point& a = p[i];
            const Point& b = p[(i + 1) % n];
            if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y)) {
                const float t = (y - a.y) / (b.y - a.y);
                if (count < 16)
                    xs[count++] = a.x + (b.x - a.x) * t + slant * (40.f - y);
            }
        }
        for (int i = 1; i < count; ++i)
            for (int j = i; j > 0 && xs[j - 1] > xs[j]; --j)
                std::swap(xs[j - 1], xs[j]);
        for (int i = 0; i + 1 < count; i += 2)
            d.rect(xs[i], y, xs[i + 1] - xs[i], step + 0.15f, c);
    }
}

// A rectangle whose chosen corners are chamfered, filled as an angular glyph.
void quad(Drawing d, float l, float t, float w, float h, Color c,
          bool tl = false, bool tr = false, bool bl = false, bool br = false)
{
    Point poly[8];
    const int n = 8;
    poly[0] = {tl ? l + cut : l, t};
    poly[1] = {tr ? l + w - cut : l + w, t};
    poly[2] = {l + w, tr ? t + cut : t};
    poly[3] = {l + w, br ? t + h - cut : t + h};
    poly[4] = {br ? l + w - cut : l + w, t + h};
    poly[5] = {bl ? l + cut : l, t + h};
    poly[6] = {l, bl ? t + h - cut : t + h};
    poly[7] = {l, tl ? t + cut : t};
    fill(d, poly, n, c);
}

} // namespace

void wordmark(Drawing d) noexcept
{
    d.snap = false;
    d.x += 21 * d.scale;
    d.y += 25 * d.scale;
    constexpr Color blush{1.f, 0.59f, 0.72f};
    // "2" - accent colour, angled free ends only so strokes stay joined
    quad(d, 0, 0, 26, 6, blush, false, true, false, false);
    quad(d, 20, 6, 6, 11, blush);
    quad(d, 0, 17, 26, 6, blush);
    quad(d, 0, 23, 6, 11, blush);
    quad(d, 0, 34, 26, 6, blush, false, false, true, false);
    // "F"
    quad(d, 36, 0, 6, 40, white);
    quad(d, 36, 0, 24, 6, white, false, true, false, false);
    quad(d, 36, 17, 18, 6, white, false, true, false, false);
    // "A"
    d.path({{70, 40}, {82, 2}, {94, 40}}, white, 6);
    d.rect(75, 19, 14, 6, white);
    // "S"
    quad(d, 106, 0, 26, 6, white, false, true, true, false);
    quad(d, 106, 6, 6, 11, white);
    quad(d, 106, 17, 26, 6, white);
    quad(d, 126, 23, 6, 11, white);
    quad(d, 106, 34, 26, 6, white, false, false, false, true);
    // "T"
    quad(d, 142, 0, 26, 6, white, true, true, false, false);
    quad(d, 152, 0, 6, 40, white);
}

void Banner::release(const vise_draw_api_v1& api) noexcept
{
    if (canvas && api.destroy_canvas)
        api.destroy_canvas(api.ctx, canvas);
    canvas = 0;
    attempted = false;
}

bool Banner::draw_image(const Drawing& d) noexcept
{
    const auto& api = d.api;
    if (pixels.empty() || !api.create_canvas || !api.update_canvas || !api.draw_canvas || !api.destroy_canvas)
        return false;

    if (!attempted) {
        attempted = true;
        canvas = api.create_canvas(api.ctx, pixel_width, pixel_height);
        if (canvas && !api.update_canvas(api.ctx, canvas, pixels.data(), pixels.size(), pixel_width * 4)) {
            api.destroy_canvas(api.ctx, canvas);
            canvas = 0;
        }
    }
    return canvas && api.draw_canvas(api.ctx, canvas, d.x, d.y, width * d.scale, header_height * d.scale,
                                     1, 1, 1, 1);
}

void Banner::draw(const Drawing& d) noexcept
{
    constexpr Color night{0.105f, 0.094f, 0.17f};
    if (draw_image(d))
        return;
    d.gradient(0, 0, width, header_height, night, {0.26f, 0.16f, 0.28f});
    wordmark(d);
}

}
