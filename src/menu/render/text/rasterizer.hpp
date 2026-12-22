#pragma once

#include "typesetter.hpp"

#include <windows.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace veyron::ui {

struct Glyphs {
    std::vector<std::uint8_t> pixels;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    float left = 0;
    float middle = 0;
    float advance = 0;
};

class Rasterizer {
public:
    static std::unique_ptr<Rasterizer> create() noexcept;
    Rasterizer(const Rasterizer&) = delete;
    Rasterizer& operator=(const Rasterizer&) = delete;
    ~Rasterizer();

    bool render(std::string_view text, Face face, int size, Glyphs& glyphs) noexcept;

private:
    template <class T>
    using Com = Microsoft::WRL::ComPtr<T>;

    struct Format {
        Face face;
        int size;
        Com<IDWriteTextFormat> format;
    };

    Rasterizer() = default;
    bool load_fonts() noexcept;
    bool name_families() noexcept;
    bool prepare_target() noexcept;
    bool reserve(std::uint32_t width, std::uint32_t height) noexcept;
    IDWriteTextFormat* format(Face face, int size) noexcept;

    Com<IDWriteFactory5> factory;
    Com<IDWriteInMemoryFontFileLoader> loader;
    Com<IDWriteFontCollection1> fonts;
    Com<ID2D1Factory> d2d;
    Com<ID2D1DCRenderTarget> target;
    Com<ID2D1SolidColorBrush> brush;
    std::vector<Format> formats;
    wchar_t families[2][64]{};
    float cap_heights[4]{};
    bool registered = false;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ original = nullptr;
    void* bits = nullptr;
    std::uint32_t capacity_width = 0;
    std::uint32_t capacity_height = 0;
};

}
