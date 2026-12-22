#pragma once

#include "menu/render/color.hpp"

#include <vise.h>

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace fast::ui {

enum class Face : std::uint8_t { display, label, strong, body, wordmark };

class Rasterizer;

class Typesetter {
public:
    Typesetter() noexcept;
    Typesetter(Typesetter&&) noexcept;
    Typesetter& operator=(Typesetter&&) noexcept;
    ~Typesetter();

    bool draw(const vise_draw_api_v1& api, std::string_view text, Face face, int size, float x, float middle,
              int align, Color color) noexcept;
    float advance(const vise_draw_api_v1& api, std::string_view text, Face face, int size) noexcept;
    void flush(const vise_draw_api_v1& api) noexcept;
    void release(const vise_draw_api_v1& api) noexcept;

private:
    struct Label;
    struct Page;
    Label* find(std::string_view text, Face face, int size) noexcept;
    Label* add(std::string_view text, Face face, int size) noexcept;
    bool place(const vise_draw_api_v1& api, Label& label) noexcept;
    bool open_page(const vise_draw_api_v1& api) noexcept;
    bool fit(Page& page, std::size_t index, Label& label) noexcept;
    void clear(Page& page) noexcept;
    bool crowded() const noexcept;

    std::unique_ptr<Rasterizer> rasterizer;
    std::vector<Label> labels;
    std::vector<Page> pages;
    std::uint64_t clock = 0;
    std::uint64_t frame = 1;
    std::uint64_t epochs = 0;
    bool unavailable = false;
    bool rejected = false;
    bool no_more_pages = false;
    bool overflowed = false;
};

}
