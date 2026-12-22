#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace veyron::update {

struct Json {
    enum class Kind : unsigned char { null, boolean, number, string, array, object };

    Kind kind = Kind::null;
    bool flag = false;
    std::string text;
    std::vector<std::string> keys;
    std::vector<Json> items;

    const Json* get(std::string_view key) const noexcept;
    std::string_view string(std::string_view key) const noexcept;
    bool is(Kind expected) const noexcept { return kind == expected; }
};

std::optional<Json> parse_json(std::string_view text);

}
