#pragma once

// 2Fast standalone self-host overlay renderer.
//
// In standalone mode there is no VISE host: this renderer speaks the exact
// vise_draw_api_v1 surface the menu already uses, draws into a CPU
// framebuffer, and presents it over the game window with UpdateLayeredWindow
// (the CptnTrainer model). The caller drives the loop — ensure_window(),
// then begin_frame()/draw/present() per frame. No threads, no render loop,
// no frame pacing here.

#include <vise.h>

#include <array>
#include <cstdint>
#include <unordered_map>
#include <vector>

// Opaque Win32 handles. windows.h typedefs these struct markers (HWND is
// `struct HWND__*`; the GDI ones come from DECLARE_HANDLE). Forward
// declarations keep <windows.h> out of this header. HGDIOBJ is not needed
// here: the DIB's original selection is kept as a plain void*.
struct HWND__;
struct HDC__;
struct HBITMAP__;

namespace fast::selfhost {

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Locates the game window (a visible top-level window of this process
    // whose title contains "Grand Theft Auto", else the largest client area)
    // and creates/resizes the click-through layered overlay to match its
    // client area. Call every frame. Returns true once the overlay is usable.
    bool ensure_window();

    // Clears the CPU framebuffer to fully transparent, refreshes viewport
    // width/height, and returns the draw API whose ctx points back at this
    // Renderer. Draw into it, then call present().
    const vise_draw_api_v1& begin_frame();

    // Presents the current framebuffer over the game client area.
    void present();

    // Releases GDI objects, the overlay window and every canvas. Idempotent.
    void destroy();

    uint32_t width() const;
    uint32_t height() const;
    bool ready() const;

private:
    struct Clip {
        float x0, y0, x1, y1;
    };

    struct Canvas {
        std::vector<uint8_t> rgba; // straight-alpha RGBA, top-left origin
        uint32_t width = 0;
        uint32_t height = 0;
    };

    // ---- static C-callback shims (VISE_CALL == __cdecl; ctx == this) ----
    static void VISE_CALL shim_draw_rect(void* ctx, float x, float y, float w, float h, float r, float g, float b,
                                         float a, float rounding);
    static void VISE_CALL shim_draw_rect_outline(void* ctx, float x, float y, float w, float h, float r, float g,
                                                 float b, float a, float rounding, float thickness);
    static void VISE_CALL shim_draw_line(void* ctx, float x1, float y1, float x2, float y2, float r, float g, float b,
                                         float a, float thickness);
    static void VISE_CALL shim_draw_text(void* ctx, float x, float y, vise_str_view_t text, float font_scale, float r,
                                         float g, float b, float a, int32_t align);
    static void VISE_CALL shim_measure_text(void* ctx, vise_str_view_t text, float font_scale, float* out_width,
                                            float* out_height);
    static void VISE_CALL shim_draw_text_px(void* ctx, float x, float y, vise_str_view_t text, float size_px,
                                            int32_t weight, float r, float g, float b, float a, int32_t align);
    static void VISE_CALL shim_measure_text_px(void* ctx, vise_str_view_t text, float size_px, int32_t weight,
                                               float* out_width, float* out_height);
    static void VISE_CALL shim_draw_rect_gradient(void* ctx, float x, float y, float w, float h, float r0, float g0,
                                                  float b0, float a0, float r1, float g1, float b1, float a1,
                                                  int32_t direction);
    static void VISE_CALL shim_push_clip_rect(void* ctx, float x, float y, float w, float h);
    static void VISE_CALL shim_pop_clip_rect(void* ctx);
    static uint32_t VISE_CALL shim_create_canvas(void* ctx, uint32_t width, uint32_t height);
    static int32_t VISE_CALL shim_update_canvas(void* ctx, uint32_t canvas_id, const uint8_t* rgba, size_t byte_len,
                                                uint32_t stride_bytes);
    static int32_t VISE_CALL shim_draw_canvas(void* ctx, uint32_t canvas_id, float x, float y, float w, float h,
                                              float r, float g, float b, float a);
    static void VISE_CALL shim_destroy_canvas(void* ctx, uint32_t canvas_id);

    // ---- impl behind the shims; noexcept so nothing escapes the C ABI ----
    void impl_draw_rect(float x, float y, float w, float h, float r, float g, float b, float a, float rounding)
        noexcept;
    void impl_draw_rect_outline(float x, float y, float w, float h, float r, float g, float b, float a, float rounding,
                                float thickness) noexcept;
    void impl_draw_line(float x1, float y1, float x2, float y2, float r, float g, float b, float a, float thickness)
        noexcept;
    void impl_draw_text(float x, float y, vise_str_view_t text, float font_scale, float r, float g, float b, float a,
                        int32_t align) noexcept;
    void impl_measure_text(vise_str_view_t text, float font_scale, float* out_width, float* out_height) noexcept;
    void impl_draw_text_px(float x, float y, vise_str_view_t text, float size_px, int32_t weight, float r, float g,
                           float b, float a, int32_t align) noexcept;
    void impl_measure_text_px(vise_str_view_t text, float size_px, int32_t weight, float* out_width,
                              float* out_height) noexcept;
    void impl_draw_rect_gradient(float x, float y, float w, float h, float r0, float g0, float b0, float a0, float r1,
                                 float g1, float b1, float a1, int32_t direction) noexcept;
    void impl_push_clip_rect(float x, float y, float w, float h) noexcept;
    void impl_pop_clip_rect() noexcept;
    uint32_t impl_create_canvas(uint32_t width, uint32_t height) noexcept;
    int32_t impl_update_canvas(uint32_t canvas_id, const uint8_t* rgba, size_t byte_len, uint32_t stride_bytes)
        noexcept;
    int32_t impl_draw_canvas(uint32_t canvas_id, float x, float y, float w, float h, float r, float g, float b,
                             float a) noexcept;
    void impl_destroy_canvas(uint32_t canvas_id) noexcept;

    // ---- helpers ----

    // Source-over blend of one straight-alpha pixel (channels already 0..1)
    // into the framebuffer at `index`.
    void blend(size_t index, float r, float g, float b, float a) noexcept;

    // Fills an axis-aligned rect, clipping to the active clip rect and the
    // framebuffer. `radius` cuts the corners by dropping corner pixels.
    void fill_rect(float x, float y, float w, float h, float r, float g, float b, float a, float radius) noexcept;

    // Strokes a rect border of `thickness` inside the rect, same clipping.
    void stroke_rect(float x, float y, float w, float h, float r, float g, float b, float a, float radius,
                     float thickness) noexcept;

    // Pixel-centre test: inside the rect whose corners are cut by `radius`?
    static bool inside_rounded(float px, float py, float x0, float y0, float x1, float y1, float radius) noexcept;

    void resize_framebuffer(uint32_t w, uint32_t h);
    bool create_overlay();
    bool ensure_dib() noexcept;

    // ---- state ----
    HWND__* game_window = nullptr;
    HWND__* overlay = nullptr;
    HDC__* overlay_dc = nullptr;
    HBITMAP__* dib = nullptr; // top-down 32bpp DIB section for present()
    void* dib_original = nullptr; // the DC's original selection, for safe swap
    void* dib_bits = nullptr;
    uint32_t dib_w = 0;
    uint32_t dib_h = 0;
    bool shown = false;

    uint32_t fb_w = 0;
    uint32_t fb_h = 0;
    int32_t client_x = 0; // client area's screen origin, refreshed by ensure_window()
    int32_t client_y = 0;
    uint32_t client_w = 0;
    uint32_t client_h = 0;

    std::vector<uint32_t> fb;    // straight-alpha BGRA packed 0xAARRGGBB, top-left origin
    vise_draw_api_v1 api_{};     // handed out by begin_frame()

    static constexpr int clip_limit = 32;
    std::array<Clip, clip_limit> clip_stack{};
    int clip_depth = 0;
    Clip clip{0.f, 0.f, 0.f, 0.f}; // active clip; default = whole framebuffer

    std::unordered_map<uint32_t, Canvas> canvases;
    uint32_t next_canvas_id = 1; // 0 is never returned (id 0 means "no canvas")
};

} // namespace fast::selfhost