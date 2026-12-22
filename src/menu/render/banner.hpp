#pragma once

#include <vise.h>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace veyron::ui {

struct Drawing;
void wordmark(Drawing d) noexcept;

class Banner {
public:
    Banner() = default;
    explicit Banner(const std::filesystem::path& path) noexcept;
    void draw(const Drawing& d) noexcept;
    void release(const vise_draw_api_v1& api) noexcept;

private:
    static constexpr unsigned pixel_width = 960;
    static constexpr unsigned pixel_height = 220;
    bool draw_image(const Drawing& d) noexcept;

    std::vector<std::uint8_t> pixels;
    std::uint32_t canvas = 0;
    bool attempted = false;
};

}
