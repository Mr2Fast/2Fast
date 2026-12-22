#include "banner.hpp"
#include "drawing.hpp"
#include "images.hpp"
#include "text/rasterizer.hpp"

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shlwapi.h>

#include <algorithm>
#include <cmath>

namespace fast::ui {

static Gdiplus::Color rgb(float r, float g, float b) noexcept
{
    return {static_cast<BYTE>(255 * r), static_cast<BYTE>(255 * g), static_cast<BYTE>(255 * b)};
}

static void compose(Gdiplus::Graphics& graphics, float scale)
{
    graphics.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);
    const Gdiplus::RectF area(0, 0, 252 * scale, header_height * scale);
    Gdiplus::LinearGradientBrush shade(area, Gdiplus::Color(140, 27, 24, 43), Gdiplus::Color(0, 27, 24, 43),
                                       Gdiplus::LinearGradientModeHorizontal);
    graphics.FillRectangle(&shade, area);
    vise_draw_api_v1 api{};
    api.ctx = &graphics;
    api.draw_line = [](void* ctx, float x, float y, float u, float v, float r, float g, float b, float, float w) {
        Gdiplus::Pen pen(rgb(r, g, b), w);
        static_cast<Gdiplus::Graphics*>(ctx)->DrawLine(&pen, x, y, u, v);
    };
    api.draw_rect = [](void* ctx, float x, float y, float w, float h, float r, float g, float b, float, float radius) {
        Gdiplus::SolidBrush brush(rgb(r, g, b));
        auto& surface = *static_cast<Gdiplus::Graphics*>(ctx);
        if (radius)
            surface.FillEllipse(&brush, x, y, w, h);
        else
            surface.FillRectangle(&brush, x, y, w, h);
    };
}

static bool render_crop(Gdiplus::Bitmap& source, int w, int h, std::uint8_t* pixels)
{
    using namespace Gdiplus;
    if (source.GetLastStatus() != Ok)
        return false;

    const float sw = static_cast<float>(source.GetWidth());
    const float sh = static_cast<float>(source.GetHeight());
    if (sw <= 0 || sh <= 0 || sw * sh > 40'000'000)
        return false;

    const float scale = std::min(sw / w, sh / h);
    const float crop_w = w * scale;
    const float crop_h = h * scale;
    const float left = (sw - crop_w) * 0.5f;
    const float top = (sh - crop_h) * 0.42f;

    Bitmap target(w, h, w * 4, PixelFormat32bppARGB, pixels);
    Graphics graphics(&target);
    graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    graphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    graphics.SetCompositingMode(CompositingModeSourceCopy);
    ImageAttributes edges;
    edges.SetWrapMode(WrapModeTileFlipXY);
    if (graphics.DrawImage(&source, RectF(0, 0, static_cast<float>(w), static_cast<float>(h)),
                           left, top, crop_w, crop_h, UnitPixel, &edges) != Ok)
        return false;
    compose(graphics, w / width);
    return graphics.GetLastStatus() == Ok;
}

static bool render_file(const std::filesystem::path& path, int w, int h, std::uint8_t* pixels)
{
    if (path.empty() || GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        return false;
    Gdiplus::Bitmap source(path.c_str());
    GUID format{};
    return source.GetLastStatus() == Gdiplus::Ok && source.GetRawFormat(&format) == Gdiplus::Ok &&
           format == Gdiplus::ImageFormatPNG && render_crop(source, w, h, pixels);
}

static bool render_builtin(int w, int h, std::uint8_t* pixels)
{
    IStream* stream = SHCreateMemStream(images::banner.data(), static_cast<UINT>(images::banner.size()));
    if (!stream)
        return false;
    bool rendered = false;
    {
        Gdiplus::Bitmap source(stream);
        rendered = render_crop(source, w, h, pixels);
    }
    stream->Release();
    return rendered;
}

static void stamp_wordmark(std::vector<std::uint8_t>& pixels, unsigned w, unsigned h) noexcept
{
    auto rasterizer = Rasterizer::create();
    if (!rasterizer)
        return;
    Glyphs glyphs;
    const float scale = static_cast<float>(w) / width;
    if (!rasterizer->render("2FAST", Face::wordmark, static_cast<int>(54.f * scale), glyphs))
        return;
    const int left = static_cast<int>(std::lround(21.f * scale - glyphs.left));
    const int top = static_cast<int>(std::lround(header_height / 2.f * scale - glyphs.middle));
    for (std::uint32_t y = 0; y < glyphs.height; ++y) {
        const int dy = top + static_cast<int>(y);
        if (dy < 0 || dy >= static_cast<int>(h))
            continue;
        auto* row = pixels.data() + static_cast<std::size_t>(dy) * w * 4;
        const auto* src = glyphs.pixels.data() + static_cast<std::size_t>(y) * glyphs.width * 4;
        for (std::uint32_t x = 0; x < glyphs.width; ++x) {
            const int dx = left + static_cast<int>(x);
            if (dx < 0 || dx >= static_cast<int>(w))
                continue;
            const std::uint8_t a = src[x * 4 + 3];
            if (!a)
                continue;
            auto* dst = row + dx * 4;
            const float k = static_cast<float>(a) / 255.f;
            for (int c = 0; c < 3; ++c)
                dst[c] = static_cast<std::uint8_t>(dst[c] * (1 - k) + 255 * k);
        }
    }
}

static bool render_plain(int w, int h, std::uint8_t* pixels)
{
    using namespace Gdiplus;
    Bitmap target(w, h, w * 4, PixelFormat32bppARGB, pixels);
    Graphics graphics(&target);
    graphics.SetCompositingMode(CompositingModeSourceCopy);
    LinearGradientBrush night(RectF(0, 0, static_cast<REAL>(w), static_cast<REAL>(h)), Gdiplus::Color(255, 27, 24, 43),
                              Gdiplus::Color(255, 66, 41, 71), LinearGradientModeHorizontal);
    night.SetWrapMode(WrapModeTileFlipXY);
    graphics.FillRectangle(&night, 0, 0, w, h);
    compose(graphics, w / width);
    return graphics.GetLastStatus() == Ok;
}

Banner::Banner(const std::filesystem::path& path) noexcept
{
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
        return;
    try {
        std::vector<std::uint8_t> bgra(pixel_width * pixel_height * 4);
        const bool file = render_file(path, pixel_width, pixel_height, bgra.data());
        const bool builtin = !file && render_builtin(pixel_width, pixel_height, bgra.data());
        const bool plain = !file && !builtin && render_plain(pixel_width, pixel_height, bgra.data());
        if (file || builtin || plain) {
            for (size_t i = 0; i < bgra.size(); i += 4)
                std::swap(bgra[i], bgra[i + 2]);
            stamp_wordmark(bgra, pixel_width, pixel_height);
            pixels.swap(bgra);
        }
    } catch (...) {
        pixels.clear();
    }
    Gdiplus::GdiplusShutdown(token);
}

}
