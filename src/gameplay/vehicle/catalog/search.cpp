#include "search.hpp"
#include "vehicles.hpp"

#include <algorithm>
#include <array>

namespace veyron::catalog {

namespace {

struct Folded {
    std::array<char, 40> text{};
    std::size_t length = 0;

    std::string_view view() const noexcept { return {text.data(), length}; }
};

char lower(char c) noexcept
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

Folded fold(std::string_view text) noexcept
{
    Folded result;
    for (const char c : text) {
        if (c == '\'')
            continue;
        if (result.length == result.text.size())
            break;
        result.text[result.length++] = lower(c);
    }
    return result;
}

enum class Match : std::uint8_t { none, prefix, inside };

Match match(std::string_view needle, const Vehicle& vehicle) noexcept
{
    const auto name = fold(vehicle.name);
    const auto model = fold(vehicle.model);
    if (name.view().starts_with(needle) || model.view().starts_with(needle))
        return Match::prefix;
    if (name.view().find(needle) != std::string_view::npos || model.view().find(needle) != std::string_view::npos)
        return Match::inside;
    return Match::none;
}

}

std::size_t search(std::string_view query, std::span<std::uint16_t> results) noexcept
{
    const auto needle = fold(query.substr(0, max_query));
    if (!needle.length || results.empty())
        return 0;

    const auto all = vehicles();
    std::size_t count = 0;
    for (const auto wanted : {Match::prefix, Match::inside}) {
        const auto start = count;
        for (std::size_t i = 0; i < all.size() && count < results.size(); ++i) {
            if (match(needle.view(), all[i]) == wanted)
                results[count++] = static_cast<std::uint16_t>(i);
        }
        std::sort(results.begin() + start, results.begin() + count, [&](std::uint16_t a, std::uint16_t b) {
            return fold(all[a].name).view() < fold(all[b].name).view();
        });
    }
    return count;
}

}
