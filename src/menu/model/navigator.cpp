#include "navigator.hpp"

#include <algorithm>

namespace veyron {

void Navigator::reset() noexcept
{
    levels = {};
    depth = 1;
}

bool Navigator::open(PageId target) noexcept
{
    if (depth == max_depth)
        return false;
    levels[depth++] = {target};
    return true;
}

bool Navigator::back() noexcept
{
    if (depth == 1)
        return false;
    levels[--depth] = {};
    return true;
}

void Navigator::move(int offset, int rows, bool wrap) noexcept
{
    if (rows <= 0)
        return;
    auto& level = levels[depth - 1];
    const int next = wrap ? (level.row + offset % rows + rows) % rows : std::clamp(level.row + offset, 0, rows - 1);
    level.row = static_cast<std::uint8_t>(next);
    reveal(rows);
}

void Navigator::select(int row, int rows) noexcept
{
    auto& level = levels[depth - 1];
    level.row = static_cast<std::uint8_t>(rows > 0 ? std::clamp(row, 0, rows - 1) : 0);
    reveal(rows);
}

void Navigator::reveal(int rows) noexcept
{
    auto& level = levels[depth - 1];
    const int visible = std::min(rows, window);
    int first = level.first;
    if (level.row < first)
        first = level.row;
    else if (level.row >= first + visible)
        first = level.row + 1 - visible;
    first = std::clamp(first, 0, std::max(0, rows - visible));
    level.first = static_cast<std::uint8_t>(first);
}

}
