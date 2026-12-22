#include "banner.hpp"
#include "drawing.hpp"

namespace fast::ui {

void wordmark(Drawing d) noexcept
{
    d.snap = false;
    d.x += 21 * d.scale;
    d.y += 25 * d.scale;
    constexpr Color blush{1.f, 0.59f, 0.72f};
    // "2" - accent colour
    d.rect(0, 0, 26, 6, blush);
    d.rect(20, 6, 6, 11, blush);
    d.rect(0, 17, 26, 6, blush);
    d.rect(0, 23, 6, 11, blush);
    d.rect(0, 34, 26, 6, blush);
    // "F"
    d.rect(36, 0, 6, 40, white);
    d.rect(36, 0, 24, 6, white);
    d.rect(36, 17, 18, 6, white);
    // "A"
    d.path({{70, 40}, {82, 2}, {94, 40}}, white, 6);
    d.rect(75, 19, 14, 6, white);
    // "S"
    d.rect(106, 0, 26, 6, white);
    d.rect(106, 6, 6, 11, white);
    d.rect(106, 17, 26, 6, white);
    d.rect(126, 23, 6, 11, white);
    d.rect(106, 34, 26, 6, white);
    // "T"
    d.rect(142, 0, 26, 6, white);
    d.rect(152, 0, 6, 40, white);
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
