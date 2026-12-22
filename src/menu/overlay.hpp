#pragma once

#include "menu.hpp"
#include "render/banner.hpp"
#include "render/text/typesetter.hpp"
#include "preview/cache.hpp"
#include "preview/canvas.hpp"

#include <vise.h>

#include <memory>

namespace veyron {

bool drawable(const vise_draw_api_v1* draw) noexcept;

class Overlay {
public:
    Overlay() = default;
    explicit Overlay(const std::filesystem::path& path) noexcept : banner(path) {}
    Overlay(const std::filesystem::path& path, preview::Source source);

    void draw(const vise_draw_api_v1& api, Menu menu, std::uint64_t now) noexcept;
    void hide(const vise_draw_api_v1& api) noexcept;
    bool photo_report(preview::Report& report) noexcept;

private:
    void draw_card(const vise_draw_api_v1& api, const Menu& menu, const ui::Drawing& panel, std::uint64_t now) noexcept;

    ui::Banner banner;
    ui::Typesetter type;
    std::unique_ptr<preview::Cache> photos;
    preview::Photo photo;
    Menu previous{};
    bool visible = false;
    std::uint64_t entered = 0;
    std::uint64_t moved = 0;
    float scroll_offset = 0;
};

}
