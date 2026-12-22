#include "typesetter.hpp"
#include "rasterizer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>

namespace veyron::ui {

namespace {

constexpr std::size_t label_limit = 96;
constexpr int largest_size = 160;
constexpr std::uint32_t page_size = 1024;
constexpr std::size_t page_limit = 2;
constexpr std::uint32_t gap = 1;

bool has_canvases(const vise_draw_api_v1& api) noexcept
{
    return api.create_canvas && api.update_canvas && api.draw_canvas && api.destroy_canvas && api.push_clip_rect &&
           api.pop_clip_rect;
}

}

struct Typesetter::Label {
    std::string text;
    Face face;
    int size;
    Glyphs glyphs;
    std::uint64_t used = 0;
    std::size_t page = 0;
    std::uint64_t epoch = 0;
    std::uint32_t u = 0;
    std::uint32_t v = 0;
};

struct Typesetter::Page {
    struct Shelf {
        std::uint32_t top;
        std::uint32_t height;
        std::uint32_t right;
    };

    std::uint32_t canvas = 0;
    std::vector<std::uint8_t> pixels;
    std::vector<Shelf> shelves;
    std::uint32_t bottom = 0;
    std::uint64_t epoch = 0;
    std::uint64_t drawn = 0;
    bool dirty = false;
};

Typesetter::Typesetter() noexcept = default;
Typesetter::Typesetter(Typesetter&&) noexcept = default;
Typesetter& Typesetter::operator=(Typesetter&&) noexcept = default;
Typesetter::~Typesetter() = default;

bool Typesetter::draw(const vise_draw_api_v1& api, std::string_view text, Face face, int size, float x,
                      float middle, int align, Color color) noexcept
{
    if (text.empty())
        return true;
    if (unavailable || rejected || size <= 0 || size > largest_size || text.size() > 255 || !has_canvases(api))
        return false;

    Label* label = find(text, face, size);
    if (!label)
        label = add(text, face, size);
    if (!label || !place(api, *label))
        return false;
    label->used = ++clock;
    auto& page = pages[label->page];
    page.drawn = frame;

    const auto& glyphs = label->glyphs;
    const float start = align == VISE_TEXT_ALIGN_CENTER  ? x - glyphs.advance / 2
                        : align == VISE_TEXT_ALIGN_RIGHT ? x - glyphs.advance
                                                         : x;
    const float left = std::round(start) - glyphs.left;
    const float top = std::round(middle - glyphs.middle);
    api.push_clip_rect(api.ctx, left, top, static_cast<float>(glyphs.width), static_cast<float>(glyphs.height));
    const bool drawn = api.draw_canvas(api.ctx, page.canvas, left - static_cast<float>(label->u),
                                       top - static_cast<float>(label->v), static_cast<float>(page_size),
                                       static_cast<float>(page_size), color.r, color.g, color.b, color.a) != 0;
    api.pop_clip_rect(api.ctx);
    return drawn;
}

float Typesetter::advance(const vise_draw_api_v1& api, std::string_view text, Face face, int size) noexcept
{
    if (text.empty())
        return 0;
    if (unavailable || size <= 0 || size > largest_size || text.size() > 255 || !has_canvases(api))
        return -1;
    Label* label = find(text, face, size);
    if (!label)
        label = add(text, face, size);
    return label ? label->glyphs.advance : -1;
}

void Typesetter::flush(const vise_draw_api_v1& api) noexcept
{
    for (auto& page : pages) {
        if (!page.dirty)
            continue;
        page.dirty = false;
        if (!api.update_canvas(api.ctx, page.canvas, page.pixels.data(), page.pixels.size(), page_size * 4)) {
            release(api);
            rejected = true;
            ++frame;
            return;
        }
    }
    if (crowded()) {
        auto oldest = std::min_element(pages.begin(), pages.end(), [](const Page& a, const Page& b) {
            return a.drawn != b.drawn ? a.drawn < b.drawn : a.bottom > b.bottom;
        });
        clear(*oldest);
    }
    overflowed = false;
    ++frame;
}

bool Typesetter::crowded() const noexcept
{
    if (pages.empty() || (pages.size() < page_limit && !no_more_pages))
        return false;
    std::uint32_t free_rows = 0;
    for (const auto& page : pages)
        free_rows += page_size - page.bottom;
    return overflowed || free_rows < page_size / 2;
}

void Typesetter::release(const vise_draw_api_v1& api) noexcept
{
    for (auto& page : pages)
        if (page.canvas && api.destroy_canvas)
            api.destroy_canvas(api.ctx, page.canvas);
    pages.clear();
    pages.shrink_to_fit();
    rejected = false;
    no_more_pages = false;
}

Typesetter::Label* Typesetter::find(std::string_view text, Face face, int size) noexcept
{
    for (auto& label : labels)
        if (label.size == size && label.face == face && label.text == text)
            return &label;
    return nullptr;
}

Typesetter::Label* Typesetter::add(std::string_view text, Face face, int size) noexcept
{
    if (!rasterizer) {
        rasterizer = Rasterizer::create();
        unavailable = !rasterizer;
        if (unavailable)
            return nullptr;
    }

    try {
        Label label{std::string(text), face, size};
        if (!rasterizer->render(text, face, size, label.glyphs))
            return nullptr;
        if (labels.size() >= label_limit) {
            const auto oldest = std::min_element(labels.begin(), labels.end(),
                                                 [](const Label& a, const Label& b) { return a.used < b.used; });
            labels.erase(oldest);
        }
        labels.push_back(std::move(label));
    } catch (...) {
        return nullptr;
    }
    return &labels.back();
}

bool Typesetter::place(const vise_draw_api_v1& api, Label& label) noexcept
{
    if (label.epoch && label.page < pages.size() && pages[label.page].epoch == label.epoch)
        return true;
    const auto& glyphs = label.glyphs;
    if (!glyphs.width || !glyphs.height || glyphs.width + gap > page_size || glyphs.height + gap > page_size)
        return false;

    for (std::size_t i = 0; i < pages.size(); ++i)
        if (fit(pages[i], i, label))
            return true;
    if (pages.size() < page_limit && !no_more_pages && open_page(api))
        return fit(pages.back(), pages.size() - 1, label);

    Page* stale = nullptr;
    for (auto& page : pages)
        if (page.drawn != frame && (!stale || page.drawn < stale->drawn))
            stale = &page;
    if (!stale) {
        overflowed = true;
        return false;
    }
    clear(*stale);
    return fit(*stale, static_cast<std::size_t>(stale - pages.data()), label);
}

bool Typesetter::open_page(const vise_draw_api_v1& api) noexcept
{
    try {
        pages.reserve(page_limit);
        Page page;
        page.pixels.assign(std::size_t{page_size} * page_size * 4, 0);
        page.canvas = api.create_canvas(api.ctx, page_size, page_size);
        if (!page.canvas) {
            no_more_pages = true;
            return false;
        }
        page.epoch = ++epochs;
        pages.push_back(std::move(page));
        return true;
    } catch (...) {
        no_more_pages = true;
        return false;
    }
}

bool Typesetter::fit(Page& page, std::size_t index, Label& label) noexcept
{
    const auto& glyphs = label.glyphs;
    const std::uint32_t width = glyphs.width + gap;
    const std::uint32_t height = glyphs.height + gap;

    Page::Shelf* best = nullptr;
    for (auto& shelf : page.shelves)
        if (shelf.height >= height && shelf.right + width <= page_size && (!best || shelf.height < best->height))
            best = &shelf;
    if (!best || best->height > height * 2) {
        if (page.bottom + height <= page_size) {
            page.shelves.push_back({page.bottom, height, 0});
            page.bottom += height;
            best = &page.shelves.back();
        } else if (!best) {
            return false;
        }
    }

    label.u = best->right;
    label.v = best->top;
    best->right += width;
    const std::size_t row = std::size_t{glyphs.width} * 4;
    for (std::uint32_t y = 0; y < glyphs.height; ++y)
        std::memcpy(page.pixels.data() + ((std::size_t{label.v} + y) * page_size + label.u) * 4,
                    glyphs.pixels.data() + y * row, row);
    label.page = index;
    label.epoch = page.epoch;
    page.dirty = true;
    return true;
}

void Typesetter::clear(Page& page) noexcept
{
    std::fill(page.pixels.begin(), page.pixels.end(), std::uint8_t{0});
    page.shelves.clear();
    page.bottom = 0;
    page.epoch = ++epochs;
    page.dirty = true;
}

}
