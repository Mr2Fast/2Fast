#pragma once

#include "page.hpp"

#include <array>
#include <cstdint>

namespace veyron {

struct Level {
    PageId page{};
    std::uint8_t row = 0;
    std::uint8_t first = 0;
};

class Navigator {
public:
    static constexpr int max_depth = 6;
    static constexpr int window = 4;

    PageId page() const noexcept { return levels[depth - 1].page; }
    int row() const noexcept { return levels[depth - 1].row; }
    int first() const noexcept { return levels[depth - 1].first; }
    int levels_open() const noexcept { return depth; }
    const Level& level(int index) const noexcept { return levels[index]; }

    void reset() noexcept;
    bool open(PageId target) noexcept;
    bool back() noexcept;
    void move(int offset, int rows, bool wrap) noexcept;
    void select(int row, int rows) noexcept;

private:
    void reveal(int rows) noexcept;

    std::array<Level, max_depth> levels{};
    std::uint8_t depth = 1;
};

}
