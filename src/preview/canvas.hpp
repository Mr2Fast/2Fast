#pragma once

#include "cache.hpp"

#include <vise.h>

#include <cstdint>

namespace veyron::preview {

class Photo {
public:
    static constexpr std::uint64_t settle_ms = 120;
    static constexpr std::uint64_t retry_ms = 1000;

    void update(const vise_draw_api_v1& api, Cache& cache, std::uint64_t key, std::uint64_t now) noexcept;
    bool ready() const noexcept { return wanted && shown == wanted && canvas; }
    bool draw(const vise_draw_api_v1& api, float x, float y, float w, float h) const noexcept;
    void release(const vise_draw_api_v1& api) noexcept;

private:
    bool upload(const vise_draw_api_v1& api, const Frame& frame, std::uint64_t now) noexcept;

    std::uint32_t canvas = 0;
    std::uint64_t wanted = 0;
    std::uint64_t shown = 0;
    std::uint64_t since = 0;
    std::uint64_t retry_at = 0;
    bool rejected = false;
};

}
