// 2Fast standalone self-host overlay renderer — see renderer.hpp.
//
// Model (from CptnTrainer): a click-through layered window tracks the game's
// client area; every present() premultiplies the CPU framebuffer into a
// top-down 32bpp DIB and pushes it with UpdateLayeredWindow + ULW_ALPHA.
//
// Return-value note for the canvas members: every consumer in this menu
// (banner.cpp, preview/canvas.cpp, typesetter.cpp) treats a NONZERO return
// from update_canvas/draw_canvas as success, so the shims return 1 on success
// and 0 on bad id / bad args. (destroy_canvas is void per vise.h.)

#include "renderer.hpp"

// windows.h would otherwise hijack min/max with macros, breaking std::min/std::max.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <utility>

namespace fast::selfhost {
namespace {

// Nominal em size for draw_text/measure_text (font_scale multiplies it).
constexpr float base_font_px = 16.0f;
// Per-character advance of the text approximation, as a fraction of em.
constexpr float char_advance = 0.55f;
// Largest canvas allocation in pixels; guards against silly sizes.
constexpr uint64_t canvas_pixel_limit = 16ull * 1024ull * 1024ull;

float clamp01(float v) noexcept { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

bool finite_positive(float v) noexcept { return std::isfinite(v) && v > 0.f; }

uint32_t pack_bgra(float r, float g, float b, float a) noexcept {
    const auto q = [](float v) {
        return static_cast<uint32_t>(clamp01(v) * 255.f + 0.5f);
    };
    return (q(a) << 24) | (q(r) << 16) | (q(g) << 8) | q(b);
}

// Game-window enumeration state, carried through EnumWindows' LPARAM.
struct Search {
    DWORD pid = 0;
    HWND overlay = nullptr; // excluded: our own layered overlay
    HWND title_hit = nullptr;
    long long title_area = 0;
    HWND largest = nullptr;
    long long largest_area = 0;
};

// EnumWindows callback: keeps the largest visible, non-minimized,
// non-layered, non-tool window of the process; a "Grand Theft Auto" title
// wins over anything else.
BOOL CALLBACK enum_proc(HWND hwnd, LPARAM lp) {
    auto* search = reinterpret_cast<Search*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid || hwnd == search->overlay)
        return TRUE;
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
        return TRUE;
    const DWORD ex = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_EXSTYLE));
    if (ex & (WS_EX_LAYERED | WS_EX_TOOLWINDOW))
        return TRUE;
    RECT rc{};
    if (!GetClientRect(hwnd, &rc) || rc.right <= 0 || rc.bottom <= 0)
        return TRUE;
    const long long area = static_cast<long long>(rc.right) * static_cast<long long>(rc.bottom);

    wchar_t title[160]{};
    if (GetWindowTextW(hwnd, title, 159) > 0) {
        wchar_t lower[160]{};
        int n = 0;
        for (; title[n] && n < 159; ++n) {
            const wchar_t c = title[n];
            lower[n] = (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c + 32) : c;
        }
        if (std::wcsstr(lower, L"grand theft auto")) {
            if (!search->title_hit || area > search->title_area) {
                search->title_hit = hwnd;
                search->title_area = area;
            }
            return TRUE;
        }
    }
    if (area > search->largest_area) {
        search->largest = hwnd;
        search->largest_area = area;
    }
    return TRUE;
}

} // namespace

// ---------------------------------------------------------------------------
// lifetime
// ---------------------------------------------------------------------------

Renderer::Renderer() {
    api_ = vise_draw_api_v1{};
    api_.size = sizeof(vise_draw_api_v1);
    api_.ctx = this;
    api_.viewport_width = 0.f;
    api_.viewport_height = 0.f;
    // Static shim table: the menu reads these pointers straight off the api.
    api_.draw_rect = &Renderer::shim_draw_rect;
    api_.draw_rect_outline = &Renderer::shim_draw_rect_outline;
    api_.draw_line = &Renderer::shim_draw_line;
    api_.draw_text = &Renderer::shim_draw_text;
    api_.measure_text = &Renderer::shim_measure_text;
    api_.draw_text_px = &Renderer::shim_draw_text_px;
    api_.measure_text_px = &Renderer::shim_measure_text_px;
    api_.draw_rect_gradient = &Renderer::shim_draw_rect_gradient;
    api_.push_clip_rect = &Renderer::shim_push_clip_rect;
    api_.pop_clip_rect = &Renderer::shim_pop_clip_rect;
    api_.create_canvas = &Renderer::shim_create_canvas;
    api_.update_canvas = &Renderer::shim_update_canvas;
    api_.draw_canvas = &Renderer::shim_draw_canvas;
    api_.destroy_canvas = &Renderer::shim_destroy_canvas;
}

Renderer::~Renderer() { destroy(); }

void Renderer::destroy() {
    canvases.clear();
    if (overlay_dc && dib) {
        if (dib_original)
            SelectObject(overlay_dc, dib_original);
        DeleteObject(dib);
    }
    dib = nullptr;
    dib_original = nullptr;
    dib_bits = nullptr;
    dib_w = 0;
    dib_h = 0;
    if (overlay_dc) {
        DeleteDC(overlay_dc);
        overlay_dc = nullptr;
    }
    if (overlay) {
        DestroyWindow(overlay);
        overlay = nullptr;
    }
    shown = false;
    game_window = nullptr;
    fb.clear();
    fb_w = 0;
    fb_h = 0;
    client_x = client_y = 0;
    client_w = client_h = 0;
    clip = {0.f, 0.f, 0.f, 0.f};
    clip_depth = 0;
    api_.viewport_width = 0.f;
    api_.viewport_height = 0.f;
}

uint32_t Renderer::width() const { return fb_w; }

uint32_t Renderer::height() const { return fb_h; }

bool Renderer::ready() const {
    return overlay != nullptr && overlay_dc != nullptr && fb_w > 0 && fb_h > 0;
}

// ---------------------------------------------------------------------------
// window tracking
// ---------------------------------------------------------------------------

bool Renderer::ensure_window() {
    Search search;
    search.pid = GetCurrentProcessId();
    search.overlay = overlay;
    EnumWindows(enum_proc, reinterpret_cast<LPARAM>(&search));

    const HWND game = search.title_hit ? search.title_hit : search.largest;
    if (!game)
        return false;
    game_window = game;

    RECT rc{};
    if (!GetClientRect(game, &rc) || rc.right <= 0 || rc.bottom <= 0)
        return false;
    POINT origin{rc.left, rc.top};
    if (!ClientToScreen(game, &origin))
        return false;
    client_x = origin.x;
    client_y = origin.y;
    client_w = static_cast<uint32_t>(rc.right);
    client_h = static_cast<uint32_t>(rc.bottom);

    if (!overlay && !create_overlay())
        return false;
    return overlay != nullptr && overlay_dc != nullptr;
}

bool Renderer::create_overlay() {
    // One process-wide class; the window proc is the default (click-through,
    // never activated).
    static const bool class_ok = [] {
        WNDCLASSW wc{};
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"2fast.selfhost.overlay";
        return RegisterClassW(&wc) != 0;
    }();
    if (!class_ok)
        return false;

    overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
                                 WS_EX_TOPMOST,
                             L"2fast.selfhost.overlay", L"2Fast overlay", WS_POPUP, 0, 0, 2, 2, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    if (!overlay)
        return false;
    overlay_dc = CreateCompatibleDC(nullptr);
    if (!overlay_dc) {
        DestroyWindow(overlay);
        overlay = nullptr;
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// frame lifecycle
// ---------------------------------------------------------------------------

const vise_draw_api_v1& Renderer::begin_frame() {
    if (client_w > 0 && client_h > 0 && (fb_w != client_w || fb_h != client_h))
        resize_framebuffer(client_w, client_h);
    std::fill(fb.begin(), fb.end(), 0u); // fully transparent
    api_.size = sizeof(vise_draw_api_v1);
    api_.ctx = this;
    api_.viewport_width = static_cast<float>(fb_w);
    api_.viewport_height = static_cast<float>(fb_h);
    return api_;
}

void Renderer::resize_framebuffer(uint32_t w, uint32_t h) {
    fb.assign(static_cast<size_t>(w) * h, 0u);
    fb_w = w;
    fb_h = h;
    clip = {0.f, 0.f, static_cast<float>(w), static_cast<float>(h)};
    clip_depth = 0;
}

void Renderer::present() {
    if (!overlay || !overlay_dc || fb_w == 0 || fb_h == 0 || fb.empty())
        return;
    if (!ensure_dib())
        return;

    // Straight-alpha BGRA -> premultiplied BGRA into the DIB (top-down).
    uint8_t* dst = static_cast<uint8_t*>(dib_bits);
    const uint32_t* src = fb.data();
    for (size_t i = 0; i < fb.size(); ++i) {
        const uint32_t p = src[i];
        const uint32_t a = (p >> 24) & 0xFFu;
        dst[i * 4 + 0] = static_cast<uint8_t>((p & 0xFFu) * a / 255u);        // B
        dst[i * 4 + 1] = static_cast<uint8_t>(((p >> 8) & 0xFFu) * a / 255u); // G
        dst[i * 4 + 2] = static_cast<uint8_t>(((p >> 16) & 0xFFu) * a / 255u); // R
        dst[i * 4 + 3] = static_cast<uint8_t>(a);
    }

    if (!shown) {
        ShowWindow(overlay, SW_SHOWNA); // show without activating
        shown = true;
    }
    POINT dst_pt{client_x, client_y};
    SIZE size{static_cast<LONG>(fb_w), static_cast<LONG>(fb_h)};
    POINT src_pt{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(overlay, nullptr, &dst_pt, &size, overlay_dc, &src_pt, 0, &blend, ULW_ALPHA);
}

bool Renderer::ensure_dib() noexcept {
    if (dib && dib_w == fb_w && dib_h == fb_h)
        return dib_bits != nullptr;
    if (dib) {
        if (overlay_dc && dib_original)
            SelectObject(overlay_dc, dib_original);
        DeleteObject(dib);
        dib = nullptr;
        dib_bits = nullptr;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = static_cast<LONG>(fb_w);
    info.bmiHeader.biHeight = -static_cast<LONG>(fb_h); // negative = top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HBITMAP created = CreateDIBSection(overlay_dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!created)
        return false;
    HGDIOBJ previous = SelectObject(overlay_dc, created);
    if (!dib_original)
        dib_original = previous; // void* member: accepts any GDI handle typedef
    dib = created;
    dib_bits = bits;
    dib_w = fb_w;
    dib_h = fb_h;
    return true;
}

// ---------------------------------------------------------------------------
// blending primitives
// ---------------------------------------------------------------------------

void Renderer::blend(size_t index, float r, float g, float b, float a) noexcept {
    if (a <= 0.f)
        return;
    a = clamp01(a);
    r = clamp01(r);
    g = clamp01(g);
    b = clamp01(b);
    const uint32_t dst = fb[index];
    const float da = static_cast<float>((dst >> 24) & 0xFFu) / 255.f;
    const float dr = static_cast<float>((dst >> 16) & 0xFFu) / 255.f;
    const float dg = static_cast<float>((dst >> 8) & 0xFFu) / 255.f;
    const float db = static_cast<float>(dst & 0xFFu) / 255.f;
    // Source-over in straight-alpha space.
    const float keep = (1.f - a) * da;
    const float oa = a + keep;
    if (oa <= 0.f) {
        fb[index] = 0;
        return;
    }
    fb[index] = pack_bgra((r * a + dr * keep) / oa, (g * a + dg * keep) / oa, (b * a + db * keep) / oa, oa);
}

bool Renderer::inside_rounded(float px, float py, float x0, float y0, float x1, float y1, float radius) noexcept {
    if (px < x0 || px >= x1 || py < y0 || py >= y1)
        return false;
    if (radius <= 0.5f)
        return true;
    float dx = 0.f;
    float dy = 0.f;
    if (px < x0 + radius)
        dx = x0 + radius - px;
    else if (px > x1 - radius)
        dx = px - (x1 - radius);
    if (py < y0 + radius)
        dy = y0 + radius - py;
    else if (py > y1 - radius)
        dy = py - (y1 - radius);
    return !(dx > 0.f && dy > 0.f && dx * dx + dy * dy > radius * radius);
}

void Renderer::fill_rect(float x, float y, float w, float h, float r, float g, float b, float a,
                         float radius) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h))
        return;
    if (w <= 0.f || h <= 0.f || a <= 0.f)
        return;
    a = clamp01(a);
    r = clamp01(r);
    g = clamp01(g);
    b = clamp01(b);
    radius = std::max(0.f, std::min(radius, std::min(w, h) * 0.5f));

    // Clip to the active rect and the framebuffer.
    const float l = std::max(std::max(x, clip.x0), 0.f);
    const float t = std::max(std::max(y, clip.y0), 0.f);
    const float rr = std::min(std::min(x + w, clip.x1), static_cast<float>(fb_w));
    const float bb = std::min(std::min(y + h, clip.y1), static_cast<float>(fb_h));
    if (rr <= l || bb <= t)
        return;
    const int x0 = static_cast<int>(std::floor(l));
    const int y0 = static_cast<int>(std::floor(t));
    const int x1 = static_cast<int>(std::ceil(rr));
    const int y1 = static_cast<int>(std::ceil(bb));
    if (x1 <= x0 || y1 <= y0)
        return;

    if (radius <= 0.5f) {
        for (int py = y0; py < y1; ++py) {
            uint32_t* row = fb.data() + static_cast<size_t>(py) * fb_w;
            for (int px = x0; px < x1; ++px)
                blend(static_cast<size_t>(py) * fb_w + px, r, g, b, a);
        }
        return;
    }
    const float rx1 = x + w;
    const float ry1 = y + h;
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            if (inside_rounded(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f, x, y, rx1, ry1, radius))
                blend(static_cast<size_t>(py) * fb_w + px, r, g, b, a);
        }
    }
}

void Renderer::stroke_rect(float x, float y, float w, float h, float r, float g, float b, float a, float radius,
                          float thickness) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h))
        return;
    if (w <= 0.f || h <= 0.f || a <= 0.f)
        return;
    thickness = std::max(0.5f, thickness);
    radius = std::max(0.f, std::min(radius, std::min(w, h) * 0.5f));

    const float l = std::max(std::max(x, clip.x0), 0.f);
    const float t = std::max(std::max(y, clip.y0), 0.f);
    const float rr = std::min(std::min(x + w, clip.x1), static_cast<float>(fb_w));
    const float bb = std::min(std::min(y + h, clip.y1), static_cast<float>(fb_h));
    if (rr <= l || bb <= t)
        return;
    const int x0 = static_cast<int>(std::floor(l));
    const int y0 = static_cast<int>(std::floor(t));
    const int x1 = static_cast<int>(std::ceil(rr));
    const int y1 = static_cast<int>(std::ceil(bb));
    if (x1 <= x0 || y1 <= y0)
        return;

    // Border = inside the outer rounded rect, outside the rect inset by
    // `thickness` (rounded by the remainder).
    const float in_r = std::max(0.f, radius - thickness);
    const float ix0 = x + thickness;
    const float iy0 = y + thickness;
    const float ix1 = x + w - thickness;
    const float iy1 = y + h - thickness;
    for (int py = y0; py < y1; ++py) {
        const float cy = static_cast<float>(py) + 0.5f;
        for (int px = x0; px < x1; ++px) {
            const float cx = static_cast<float>(px) + 0.5f;
            if (!inside_rounded(cx, cy, x, y, x + w, y + h, radius))
                continue;
            if (inside_rounded(cx, cy, ix0, iy0, ix1, iy1, in_r))
                continue;
            blend(static_cast<size_t>(py) * fb_w + px, r, g, b, clamp01(a));
        }
    }
}

// ---------------------------------------------------------------------------
// C shims
// ---------------------------------------------------------------------------

void VISE_CALL Renderer::shim_draw_rect(void* ctx, float x, float y, float w, float h, float r, float g, float b,
                                        float a, float rounding) {
    static_cast<Renderer*>(ctx)->impl_draw_rect(x, y, w, h, r, g, b, a, rounding);
}

void VISE_CALL Renderer::shim_draw_rect_outline(void* ctx, float x, float y, float w, float h, float r, float g,
                                                float b, float a, float rounding, float thickness) {
    static_cast<Renderer*>(ctx)->impl_draw_rect_outline(x, y, w, h, r, g, b, a, rounding, thickness);
}

void VISE_CALL Renderer::shim_draw_line(void* ctx, float x1, float y1, float x2, float y2, float r, float g, float b,
                                        float a, float thickness) {
    static_cast<Renderer*>(ctx)->impl_draw_line(x1, y1, x2, y2, r, g, b, a, thickness);
}

void VISE_CALL Renderer::shim_draw_text(void* ctx, float x, float y, vise_str_view_t text, float font_scale, float r,
                                        float g, float b, float a, int32_t align) {
    static_cast<Renderer*>(ctx)->impl_draw_text(x, y, text, font_scale, r, g, b, a, align);
}

void VISE_CALL Renderer::shim_measure_text(void* ctx, vise_str_view_t text, float font_scale, float* out_width,
                                           float* out_height) {
    static_cast<Renderer*>(ctx)->impl_measure_text(text, font_scale, out_width, out_height);
}

void VISE_CALL Renderer::shim_draw_text_px(void* ctx, float x, float y, vise_str_view_t text, float size_px,
                                           int32_t weight, float r, float g, float b, float a, int32_t align) {
    static_cast<Renderer*>(ctx)->impl_draw_text_px(x, y, text, size_px, weight, r, g, b, a, align);
}

void VISE_CALL Renderer::shim_measure_text_px(void* ctx, vise_str_view_t text, float size_px, int32_t weight,
                                              float* out_width, float* out_height) {
    static_cast<Renderer*>(ctx)->impl_measure_text_px(text, size_px, weight, out_width, out_height);
}

void VISE_CALL Renderer::shim_draw_rect_gradient(void* ctx, float x, float y, float w, float h, float r0, float g0,
                                                 float b0, float a0, float r1, float g1, float b1, float a1,
                                                 int32_t direction) {
    static_cast<Renderer*>(ctx)->impl_draw_rect_gradient(x, y, w, h, r0, g0, b0, a0, r1, g1, b1, a1, direction);
}

void VISE_CALL Renderer::shim_push_clip_rect(void* ctx, float x, float y, float w, float h) {
    static_cast<Renderer*>(ctx)->impl_push_clip_rect(x, y, w, h);
}

void VISE_CALL Renderer::shim_pop_clip_rect(void* ctx) {
    static_cast<Renderer*>(ctx)->impl_pop_clip_rect();
}

uint32_t VISE_CALL Renderer::shim_create_canvas(void* ctx, uint32_t width, uint32_t height) {
    return static_cast<Renderer*>(ctx)->impl_create_canvas(width, height);
}

int32_t VISE_CALL Renderer::shim_update_canvas(void* ctx, uint32_t canvas_id, const uint8_t* rgba, size_t byte_len,
                                               uint32_t stride_bytes) {
    return static_cast<Renderer*>(ctx)->impl_update_canvas(canvas_id, rgba, byte_len, stride_bytes);
}

int32_t VISE_CALL Renderer::shim_draw_canvas(void* ctx, uint32_t canvas_id, float x, float y, float w, float h,
                                             float r, float g, float b, float a) {
    return static_cast<Renderer*>(ctx)->impl_draw_canvas(canvas_id, x, y, w, h, r, g, b, a);
}

void VISE_CALL Renderer::shim_destroy_canvas(void* ctx, uint32_t canvas_id) {
    static_cast<Renderer*>(ctx)->impl_destroy_canvas(canvas_id);
}

// ---------------------------------------------------------------------------
// draw implementations (noexcept: nothing escapes the C ABI)
// ---------------------------------------------------------------------------

void Renderer::impl_draw_rect(float x, float y, float w, float h, float r, float g, float b, float a,
                              float rounding) noexcept {
    fill_rect(x, y, w, h, r, g, b, a, rounding);
}

void Renderer::impl_draw_rect_outline(float x, float y, float w, float h, float r, float g, float b, float a,
                                      float rounding, float thickness) noexcept {
    stroke_rect(x, y, w, h, r, g, b, a, rounding, thickness);
}

void Renderer::impl_draw_line(float x1, float y1, float x2, float y2, float r, float g, float b, float a,
                              float thickness) noexcept {
    if (!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2))
        return;
    if (a <= 0.f)
        return;
    a = clamp01(a);
    r = clamp01(r);
    g = clamp01(g);
    b = clamp01(b);
    const float half = std::max(0.5f, thickness) * 0.5f;

    // Clip the segment's bounding box to the active rect and framebuffer.
    const float l = std::max(std::max(std::min(x1, x2) - half, clip.x0), 0.f);
    const float t = std::max(std::max(std::min(y1, y2) - half, clip.y0), 0.f);
    const float rr = std::min(std::min(std::max(x1, x2) + half, clip.x1), static_cast<float>(fb_w));
    const float bb = std::min(std::min(std::max(y1, y2) + half, clip.y1), static_cast<float>(fb_h));
    if (rr <= l || bb <= t)
        return;
    const int x0 = static_cast<int>(std::floor(l));
    const int y0 = static_cast<int>(std::floor(t));
    const int x1i = static_cast<int>(std::ceil(rr));
    const int y1i = static_cast<int>(std::ceil(bb));
    if (x1i <= x0 || y1i <= y0)
        return;

    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float len2 = dx * dx + dy * dy;
    const float reach = half * half;
    for (int py = y0; py < y1i; ++py) {
        const float cy = static_cast<float>(py) + 0.5f;
        for (int px = x0; px < x1i; ++px) {
            const float cx = static_cast<float>(px) + 0.5f;
            float u = 0.f;
            if (len2 > 0.f)
                u = ((cx - x1) * dx + (cy - y1) * dy) / len2;
            u = clamp01(u);
            const float qx = x1 + u * dx - cx;
            const float qy = y1 + u * dy - cy;
            if (qx * qx + qy * qy <= reach)
                blend(static_cast<size_t>(py) * fb_w + px, r, g, b, a);
        }
    }
}

void Renderer::impl_draw_rect_gradient(float x, float y, float w, float h, float r0, float g0, float b0, float a0,
                                       float r1, float g1, float b1, float a1, int32_t direction) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h))
        return;
    if (w <= 0.f || h <= 0.f || a0 <= 0.f || a1 <= 0.f)
        return;

    const float l = std::max(std::max(x, clip.x0), 0.f);
    const float t = std::max(std::max(y, clip.y0), 0.f);
    const float rr = std::min(std::min(x + w, clip.x1), static_cast<float>(fb_w));
    const float bb = std::min(std::min(y + h, clip.y1), static_cast<float>(fb_h));
    if (rr <= l || bb <= t)
        return;
    const int x0 = static_cast<int>(std::floor(l));
    const int y0 = static_cast<int>(std::floor(t));
    const int x1 = static_cast<int>(std::ceil(rr));
    const int y1 = static_cast<int>(std::ceil(bb));
    if (x1 <= x0 || y1 <= y0)
        return;

    const bool vertical = direction == VISE_GRADIENT_VERTICAL;
    const float span = vertical ? h : w;
    if (span <= 0.f)
        return;
    for (int py = y0; py < y1; ++py) {
        const float fy = vertical ? clamp01((static_cast<float>(py) + 0.5f - y) / span) : 0.f;
        for (int px = x0; px < x1; ++px) {
            const float fx = vertical ? 0.f : clamp01((static_cast<float>(px) + 0.5f - x) / span);
            const float t = vertical ? fy : fx;
            blend(static_cast<size_t>(py) * fb_w + px, r0 + (r1 - r0) * t, g0 + (g1 - g0) * t, b0 + (b1 - b0) * t,
                  a0 + (a1 - a0) * t);
        }
    }
}

// ---------------------------------------------------------------------------
// clip stack
// ---------------------------------------------------------------------------

void Renderer::impl_push_clip_rect(float x, float y, float w, float h) noexcept {
    if (clip_depth >= clip_limit)
        return; // stack full: ignore (the menu nests 1-2 deep)
    Clip next{x, y, x + w, y + h};
    if (next.x0 > next.x1)
        std::swap(next.x0, next.x1);
    if (next.y0 > next.y1)
        std::swap(next.y0, next.y1);
    next.x0 = std::max(next.x0, 0.f);
    next.y0 = std::max(next.y0, 0.f);
    next.x1 = std::min(next.x1, static_cast<float>(fb_w));
    next.y1 = std::min(next.y1, static_cast<float>(fb_h));
    Clip out{std::max(clip.x0, next.x0), std::max(clip.y0, next.y0), std::min(clip.x1, next.x1),
             std::min(clip.y1, next.y1)};
    clip_stack[clip_depth++] = out;
    clip = out;
}

void Renderer::impl_pop_clip_rect() noexcept {
    if (clip_depth <= 0)
        return;
    clip_depth--;
    clip = clip_depth > 0 ? clip_stack[clip_depth - 1]
                          : Clip{0.f, 0.f, static_cast<float>(fb_w), static_cast<float>(fb_h)};
}

// ---------------------------------------------------------------------------
// canvases
//
// create_canvas returns an id > 0 (0 = failure). update_canvas/draw_canvas
// return 1 on success, 0 on bad id / bad args — matching what every consumer
// in this menu checks (nonzero = success). destroy_canvas is void per vise.h.
// ---------------------------------------------------------------------------

uint32_t Renderer::impl_create_canvas(uint32_t width, uint32_t height) noexcept {
    if (width == 0 || height == 0)
        return 0;
    if (static_cast<uint64_t>(width) * height > canvas_pixel_limit)
        return 0;
    try {
        Canvas canvas;
        canvas.width = width;
        canvas.height = height;
        canvas.rgba.assign(static_cast<size_t>(width) * height * 4, 0);
        const uint32_t id = next_canvas_id++;
        canvases.emplace(id, std::move(canvas));
        return id;
    } catch (...) {
        return 0;
    }
}

int32_t Renderer::impl_update_canvas(uint32_t canvas_id, const uint8_t* rgba, size_t byte_len,
                                     uint32_t stride_bytes) noexcept {
    auto it = canvases.find(canvas_id);
    if (it == canvases.end() || !rgba)
        return 0;
    Canvas& canvas = it->second;
    const uint32_t row_bytes = canvas.width * 4;
    if (stride_bytes < row_bytes)
        return 0;
    const size_t needed = static_cast<size_t>(stride_bytes) * canvas.height;
    if (byte_len < needed)
        return 0;
    uint8_t* dst = canvas.rgba.data();
    for (uint32_t row = 0; row < canvas.height; ++row)
        std::memcpy(dst + static_cast<size_t>(row) * row_bytes, rgba + static_cast<size_t>(row) * stride_bytes,
                    row_bytes);
    return 1;
}

int32_t Renderer::impl_draw_canvas(uint32_t canvas_id, float x, float y, float w, float h, float r, float g, float b,
                                   float a) noexcept {
    auto it = canvases.find(canvas_id);
    if (it == canvases.end() || it->second.rgba.empty())
        return 0;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h))
        return 0;
    if (w <= 0.f || h <= 0.f || a <= 0.f)
        return 0;
    a = clamp01(a);
    r = clamp01(r);
    g = clamp01(g);
    b = clamp01(b);

    const Canvas& canvas = it->second;
    const float sx = static_cast<float>(canvas.width) / w;
    const float sy = static_cast<float>(canvas.height) / h;

    // Clip to the active rect and framebuffer; nearest-neighbour sampling of
    // the whole buffer onto (x, y, w, h); tint multiplies the source.
    const float l = std::max(std::max(x, clip.x0), 0.f);
    const float t = std::max(std::max(y, clip.y0), 0.f);
    const float rr = std::min(std::min(x + w, clip.x1), static_cast<float>(fb_w));
    const float bb = std::min(std::min(y + h, clip.y1), static_cast<float>(fb_h));
    if (rr <= l || bb <= t)
        return 0; // nothing visible, still a valid draw
    const int x0 = static_cast<int>(std::floor(l));
    const int y0 = static_cast<int>(std::floor(t));
    const int x1 = static_cast<int>(std::ceil(rr));
    const int y1 = static_cast<int>(std::ceil(bb));
    if (x1 <= x0 || y1 <= y0)
        return 0;
    const int umax = static_cast<int>(canvas.width) - 1;
    const int vmax = static_cast<int>(canvas.height) - 1;
    for (int py = y0; py < y1; ++py) {
        const float v = std::clamp((static_cast<float>(py) + 0.5f - y) * sy, 0.f, static_cast<float>(vmax));
        const uint8_t* row = canvas.rgba.data() + static_cast<size_t>(static_cast<int>(v)) * canvas.width * 4;
        for (int px = x0; px < x1; ++px) {
            const float u = std::clamp((static_cast<float>(px) + 0.5f - x) * sx, 0.f, static_cast<float>(umax));
            const uint8_t* s = row + static_cast<size_t>(static_cast<int>(u)) * 4;
            blend(static_cast<size_t>(py) * fb_w + px, s[0] / 255.f * r, s[1] / 255.f * g, s[2] / 255.f * b,
                  s[3] / 255.f * a);
        }
    }
    return 1;
}

void Renderer::impl_destroy_canvas(uint32_t canvas_id) noexcept {
    canvases.erase(canvas_id);
}

// ---------------------------------------------------------------------------
// text
//
// The menu's primary text goes through the Typesetter (canvas API); grep
// shows draw_text is never called directly, so impl_draw_text is a safe
// no-op. draw_text_px IS called directly (menu/overlay.cpp fallback via
// Drawing::text), so it draws a solid placeholder block over the measured
// extent. measure_text / measure_text_px return approximations:
// width ~= char_advance * em * length, height ~= em. No rasterizer here.
// ---------------------------------------------------------------------------

void Renderer::impl_measure_text(vise_str_view_t text, float font_scale, float* out_width, float* out_height)
    noexcept {
    if (out_width)
        *out_width = 0.f;
    if (out_height)
        *out_height = 0.f;
    if (!text.data || text.len == 0 || !finite_positive(font_scale))
        return;
    const float size = base_font_px * font_scale;
    if (out_width)
        *out_width = char_advance * size * static_cast<float>(text.len);
    if (out_height)
        *out_height = size;
}

void Renderer::impl_measure_text_px(vise_str_view_t text, float size_px, int32_t weight, float* out_width,
                                    float* out_height) noexcept {
    (void)weight; // accepted but unused: there is no rasterizer here
    if (out_width)
        *out_width = 0.f;
    if (out_height)
        *out_height = 0.f;
    if (!text.data || text.len == 0 || !finite_positive(size_px))
        return;
    if (out_width)
        *out_width = char_advance * size_px * static_cast<float>(text.len);
    if (out_height)
        *out_height = size_px;
}

void Renderer::impl_draw_text(float x, float y, vise_str_view_t text, float font_scale, float r, float g, float b,
                              float a, int32_t align) noexcept {
    (void)x;
    (void)y;
    (void)text;
    (void)font_scale;
    (void)r;
    (void)g;
    (void)b;
    (void)a;
    (void)align;
    // Safe no-op: the menu never calls draw_text directly (it goes through
    // the Typesetter canvas or draw_text_px). measure_text still approximates.
}

void Renderer::impl_draw_text_px(float x, float y, vise_str_view_t text, float size_px, int32_t weight, float r,
                                 float g, float b, float a, int32_t align) noexcept {
    // Fallback path (Drawing::text in menu/overlay.cpp): no rasterizer here,
    // so draw a solid placeholder over the measured extent, honouring align.
    float w = 0.f;
    float h = 0.f;
    impl_measure_text_px(text, size_px, weight, &w, &h);
    if (text.len == 0 || w <= 0.f || h <= 0.f || a <= 0.f)
        return;
    if (align == VISE_TEXT_ALIGN_CENTER)
        x -= w * 0.5f;
    else if (align == VISE_TEXT_ALIGN_RIGHT)
        x -= w;
    fill_rect(x, y, w, h, r, g, b, a, 0.f);
}

} // namespace fast::selfhost