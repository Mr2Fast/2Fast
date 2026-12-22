#include "json.hpp"

#include <cstdint>

namespace veyron::update {

namespace {

constexpr int deepest = 32;

class Reader {
public:
    explicit Reader(std::string_view text) noexcept : text(text) {}

    bool value(Json& out, int depth)
    {
        if (depth > deepest)
            return false;
        skip_space();
        if (at >= text.size())
            return false;
        switch (text[at]) {
        case '{': return object(out, depth);
        case '[': return array(out, depth);
        case '"':
            out.kind = Json::Kind::string;
            return string(out.text);
        case 't': return word("true", out, true);
        case 'f': return word("false", out, false);
        case 'n':
            out.kind = Json::Kind::null;
            return literal("null");
        default: return number(out);
        }
    }

    bool finished() noexcept
    {
        skip_space();
        return at == text.size();
    }

private:
    void skip_space() noexcept
    {
        while (at < text.size() && (text[at] == ' ' || text[at] == '\t' || text[at] == '\n' || text[at] == '\r'))
            ++at;
    }

    bool literal(std::string_view expected) noexcept
    {
        if (text.substr(at, expected.size()) != expected)
            return false;
        at += expected.size();
        return true;
    }

    bool word(std::string_view expected, Json& out, bool flag) noexcept
    {
        out.kind = Json::Kind::boolean;
        out.flag = flag;
        return literal(expected);
    }

    bool number(Json& out)
    {
        const auto start = at;
        while (at < text.size()) {
            const char c = text[at];
            if ((c < '0' || c > '9') && c != '-' && c != '+' && c != '.' && c != 'e' && c != 'E')
                break;
            ++at;
        }
        if (at == start)
            return false;
        out.kind = Json::Kind::number;
        out.text.assign(text.substr(start, at - start));
        return true;
    }

    bool hex(std::uint32_t& code) noexcept
    {
        if (at + 4 > text.size())
            return false;
        code = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = text[at++];
            code <<= 4;
            if (c >= '0' && c <= '9')
                code |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f')
                code |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                code |= static_cast<std::uint32_t>(c - 'A' + 10);
            else
                return false;
        }
        return true;
    }

    static void append_utf8(std::string& out, std::uint32_t code)
    {
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    bool escape(std::string& out)
    {
        if (at >= text.size())
            return false;
        const char c = text[at++];
        switch (c) {
        case '"': out += '"'; return true;
        case '\\': out += '\\'; return true;
        case '/': out += '/'; return true;
        case 'b': out += '\b'; return true;
        case 'f': out += '\f'; return true;
        case 'n': out += '\n'; return true;
        case 'r': out += '\r'; return true;
        case 't': out += '\t'; return true;
        case 'u': break;
        default: return false;
        }
        std::uint32_t code = 0;
        if (!hex(code))
            return false;
        if (code >= 0xD800 && code <= 0xDBFF) {
            std::uint32_t low = 0;
            if (!literal("\\u") || !hex(low) || low < 0xDC00 || low > 0xDFFF)
                return false;
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        } else if (code >= 0xDC00 && code <= 0xDFFF) {
            return false;
        }
        append_utf8(out, code);
        return true;
    }

    bool string(std::string& out)
    {
        ++at;
        out.clear();
        while (at < text.size()) {
            const char c = text[at++];
            if (c == '"')
                return true;
            if (static_cast<unsigned char>(c) < 0x20)
                return false;
            if (c == '\\') {
                if (!escape(out))
                    return false;
            } else {
                out += c;
            }
        }
        return false;
    }

    bool array(Json& out, int depth)
    {
        ++at;
        out.kind = Json::Kind::array;
        skip_space();
        if (at < text.size() && text[at] == ']') {
            ++at;
            return true;
        }
        while (true) {
            out.items.emplace_back();
            if (!value(out.items.back(), depth + 1))
                return false;
            skip_space();
            if (at >= text.size())
                return false;
            if (text[at] == ']') {
                ++at;
                return true;
            }
            if (text[at++] != ',')
                return false;
        }
    }

    bool object(Json& out, int depth)
    {
        ++at;
        out.kind = Json::Kind::object;
        skip_space();
        if (at < text.size() && text[at] == '}') {
            ++at;
            return true;
        }
        while (true) {
            skip_space();
            if (at >= text.size() || text[at] != '"')
                return false;
            out.keys.emplace_back();
            if (!string(out.keys.back()))
                return false;
            skip_space();
            if (at >= text.size() || text[at++] != ':')
                return false;
            out.items.emplace_back();
            if (!value(out.items.back(), depth + 1))
                return false;
            skip_space();
            if (at >= text.size())
                return false;
            if (text[at] == '}') {
                ++at;
                return true;
            }
            if (text[at++] != ',')
                return false;
        }
    }

    std::string_view text;
    std::size_t at = 0;
};

}

const Json* Json::get(std::string_view key) const noexcept
{
    if (kind != Kind::object)
        return nullptr;
    for (std::size_t i = 0; i < keys.size() && i < items.size(); ++i) {
        if (keys[i] == key)
            return &items[i];
    }
    return nullptr;
}

std::string_view Json::string(std::string_view key) const noexcept
{
    const auto* found = get(key);
    return found && found->kind == Kind::string ? std::string_view(found->text) : std::string_view{};
}

std::optional<Json> parse_json(std::string_view text)
{
    try {
        Reader reader(text);
        Json root;
        if (!reader.value(root, 0) || !reader.finished())
            return std::nullopt;
        return root;
    } catch (...) {
        return std::nullopt;
    }
}

}
