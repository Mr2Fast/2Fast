#include "canvas.hpp"

namespace veyron::preview {

void Photo::update(const vise_draw_api_v1& api, Cache& cache, std::uint64_t key, std::uint64_t now) noexcept
{
    if (key != wanted) {
        wanted = key;
        since = now;
    }
    if (!key || shown == key || rejected || now < retry_at)
        return;
    const auto frame = cache.get(key);
    if (frame && now - since >= settle_ms && upload(api, *frame, now))
        shown = key;
}

bool Photo::upload(const vise_draw_api_v1& api, const Frame& frame, std::uint64_t now) noexcept
{
    if (!api.create_canvas || !api.update_canvas || !api.draw_canvas || !api.destroy_canvas ||
        frame.rgba.size() != static_cast<std::size_t>(Frame::width) * Frame::height * 4)
        return false;
    if (!canvas)
        canvas = api.create_canvas(api.ctx, Frame::width, Frame::height);
    if (!canvas) {
        retry_at = now + retry_ms;
        return false;
    }
    if (api.update_canvas(api.ctx, canvas, frame.rgba.data(), frame.rgba.size(), Frame::width * 4))
        return true;
    api.destroy_canvas(api.ctx, canvas);
    canvas = 0;
    shown = 0;
    rejected = true;
    return false;
}

bool Photo::draw(const vise_draw_api_v1& api, float x, float y, float w, float h) const noexcept
{
    return ready() && api.draw_canvas(api.ctx, canvas, x, y, w, h, 1, 1, 1, 1) != 0;
}

void Photo::release(const vise_draw_api_v1& api) noexcept
{
    if (canvas && api.destroy_canvas)
        api.destroy_canvas(api.ctx, canvas);
    canvas = 0;
    wanted = 0;
    shown = 0;
    retry_at = 0;
    rejected = false;
}

}
