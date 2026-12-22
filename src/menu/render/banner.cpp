#include "banner.hpp"
#include "drawing.hpp"

namespace veyron::ui {

void wordmark(Drawing d) noexcept
{
    d.snap = false;
    d.x += 21 * d.scale;
    d.y += 25 * d.scale;
    constexpr Color blush{1.f, 0.59f, 0.72f};
    d.path({{0, 0}, {11, 0}, {19, 20}, {27, 0}, {38, 0}, {21, 38}, {17, 38}, {0, 0}}, blush, 3);
    d.circle(0, 0, 1.5f, blush);
    d.rect(45, 0, 6, 39, white);
    d.rect(49, 0, 16, 6, white);
    d.rect(49, 16, 13, 6, white);
    d.rect(49, 33, 16, 6, white);
    d.path({{72, 1}, {81, 21}, {90, 1}}, white, 6);
    d.rect(78, 20, 6, 19, white);
    d.rect(98, 0, 6, 39, white);
    d.rect(102, 0, 7, 6, white);
    d.rect(102, 17, 7, 6, white);
    d.arc(109, 11.5f, 8.5f, -1.57f, 1.57f, white, 6);
    d.line(109, 20, 118, 38, white, 6);
    d.arc(139, 12, 9, 3.14f, 6.29f, white, 6);
    d.arc(139, 27, 9, 0, 3.15f, white, 6);
    d.rect(127, 11, 6, 17, white);
    d.rect(145, 11, 6, 17, white);
    d.rect(159, 0, 6, 39, white);
    d.line(162, 1, 179, 38, white, 5);
    d.rect(176, 0, 6, 39, white);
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
