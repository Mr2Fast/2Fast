#include "release.hpp"
#include "json.hpp"

namespace veyron::update {

namespace {

bool hex_digest(std::string_view text, Digest& digest) noexcept
{
    if (text.size() != digest.size() * 2)
        return false;
    const auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < digest.size(); ++i) {
        const int high = nibble(text[2 * i]);
        const int low = nibble(text[2 * i + 1]);
        if (high < 0 || low < 0)
            return false;
        digest[i] = static_cast<std::uint8_t>(high << 4 | low);
    }
    return true;
}

bool parse_abi(std::string_view text, std::uint16_t& major, std::uint16_t& minor) noexcept
{
    const auto dot = text.find('.');
    if (dot == std::string_view::npos)
        return false;
    const auto whole = [](std::string_view part, std::uint16_t& value) {
        const auto [end, error] = std::from_chars(part.data(), part.data() + part.size(), value);
        return error == std::errc{} && end == part.data() + part.size() && !part.empty();
    };
    return whole(text.substr(0, dot), major) && whole(text.substr(dot + 1), minor);
}

bool safe_asset(std::string_view name) noexcept
{
    if (name.size() < 5 || name.size() > 64 || !name.ends_with(".asi") || name.front() == '.')
        return false;
    for (const char c : name) {
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                           c == '.' || c == '-' || c == '_';
        if (!plain)
            return false;
    }
    return true;
}

std::string plain_text(std::string_view line)
{
    std::string text;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (c == '`' || c == '*')
            continue;
        if (c == ']' && i + 1 < line.size() && line[i + 1] == '(') {
            const auto close = line.find(')', i + 2);
            if (close != std::string_view::npos) {
                i = close;
                continue;
            }
        }
        if (c == '[')
            continue;
        if ((c == ' ' || c == '\t') && (text.empty() || text.back() == ' '))
            continue;
        text += c == '\t' ? ' ' : c;
    }
    while (!text.empty() && text.back() == ' ')
        text.pop_back();
    return text;
}

}

const Asset* Release::find(std::string_view name) const noexcept
{
    for (const auto& asset : assets) {
        if (asset.name == name)
            return &asset;
    }
    return nullptr;
}

std::optional<Release> parse_release(std::string_view json)
{
    const auto root = parse_json(json);
    if (!root || !root->is(Json::Kind::object))
        return std::nullopt;
    for (const auto* flag : {root->get("draft"), root->get("prerelease")}) {
        if (flag && flag->is(Json::Kind::boolean) && flag->flag)
            return std::nullopt;
    }
    const auto version = parse_version(root->string("tag_name"));
    if (!version)
        return std::nullopt;

    Release release;
    release.version = *version;
    release.notes = root->string("body");
    if (const auto* assets = root->get("assets"); assets && assets->is(Json::Kind::array)) {
        for (const auto& item : assets->items) {
            const auto name = item.string("name");
            const auto url = item.string("browser_download_url");
            if (!name.empty() && !url.empty())
                release.assets.push_back({std::string(name), std::string(url)});
        }
    }
    return release;
}

std::optional<Manifest> parse_manifest(std::string_view json)
{
    const auto root = parse_json(json);
    if (!root || !root->is(Json::Kind::object))
        return std::nullopt;
    const auto version = parse_version(root->string("version"));
    Manifest manifest;
    if (!version || !hex_digest(root->string("sha256"), manifest.sha256) ||
        !parse_abi(root->string("vise_abi"), manifest.abi_major, manifest.abi_minor))
        return std::nullopt;
    manifest.version = *version;
    manifest.asset = root->string("asset");
    manifest.game_build = root->string("game_build");
    if (manifest.asset.empty() || manifest.game_build.empty())
        return std::nullopt;
    return manifest;
}

Verdict judge(const Release& release, const Manifest& manifest, const Host& host) noexcept
{
    if (manifest.version != release.version)
        return Verdict::mismatched;
    if (!safe_asset(manifest.asset) || !release.find(manifest.asset))
        return Verdict::unsafe;
    if (manifest.version <= host.running)
        return Verdict::current;
    if (manifest.abi_major != host.abi_major || manifest.abi_minor > host.abi_minor ||
        manifest.game_build != host.game_build)
        return Verdict::incompatible;
    return Verdict::newer;
}

std::string first_bullet(std::string_view notes, std::size_t limit)
{
    while (!notes.empty()) {
        const auto end = notes.find('\n');
        auto line = notes.substr(0, end);
        notes = end == std::string_view::npos ? std::string_view{} : notes.substr(end + 1);
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix(1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix(1);
        if (!line.starts_with("- ") && !line.starts_with("* "))
            continue;
        auto text = plain_text(line.substr(2));
        if (text.empty())
            continue;
        if (text.size() <= limit)
            return text;
        auto cut = text.rfind(' ', limit);
        if (cut == std::string::npos || cut < limit / 2) {
            cut = limit;
            while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80)
                --cut;
        }
        while (cut > 0 && (text[cut - 1] == ',' || text[cut - 1] == ' ' || text[cut - 1] == '.'))
            --cut;
        text.resize(cut);
        return text + "\xE2\x80\xA6";
    }
    return {};
}

}
