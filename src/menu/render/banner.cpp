#include "banner.hpp"
#include "drawing.hpp"

namespace fast::ui {

void wordmark(Drawing d) noexcept
{
    d.snap = false;
    d.x += 21 * d.scale;
    // Pricedown lettering so the wordmark reads like the GTA logo type.
    d.text("2FAST", 0, header_height / 2.f, 54.f, white, VISE_TEXT_ALIGN_LEFT, Face::wordmark);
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
    if (!draw_image(d)) {
        d.gradient(0, 0, width, header_height, night, {0.26f, 0.16f, 0.28f});
        wordmark(d);
    }
}

}
