#pragma once

#include <charconv>
#include <compare>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>

namespace veyron::update {

struct Version {
    std::uint16_t major = 0;
    std::uint16_t minor = 0;
    std::uint16_t patch = 0;

    auto operator<=>(const Version&) const = default;
    bool empty() const noexcept { return !major && !minor && !patch; }
};

inline std::optional<Version> parse_version(std::string_view text) noexcept
{
    if (!text.empty() && (text.front() == 'v' || text.front() == 'V'))
        text.remove_prefix(1);
    std::uint16_t parts[3]{};
    for (int i = 0; i < 3; ++i) {
        const auto* start = text.data();
        const auto [end, error] = std::from_chars(start, start + text.size(), parts[i]);
        if (error != std::errc{} || end == start)
            return std::nullopt;
        text.remove_prefix(static_cast<std::size_t>(end - start));
        if (i == 2)
            break;
        if (text.empty() || text.front() != '.')
            return std::nullopt;
        text.remove_prefix(1);
    }
    if (!text.empty())
        return std::nullopt;
    return Version{parts[0], parts[1], parts[2]};
}

inline int format_version(Version version, char* buffer, std::size_t size) noexcept
{
    return std::snprintf(buffer, size, "%u.%u.%u", static_cast<unsigned>(version.major),
                         static_cast<unsigned>(version.minor), static_cast<unsigned>(version.patch));
}

}
