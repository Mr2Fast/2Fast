#pragma once

#include "version.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace veyron::update {

using Digest = std::array<std::uint8_t, 32>;

inline constexpr std::string_view manifest_name = "update.json";

struct Asset {
    std::string name;
    std::string url;
};

struct Release {
    Version version;
    std::string notes;
    std::vector<Asset> assets;

    const Asset* find(std::string_view name) const noexcept;
};

struct Manifest {
    Version version;
    std::string asset;
    Digest sha256{};
    std::uint16_t abi_major = 0;
    std::uint16_t abi_minor = 0;
    std::string game_build;
};

struct Host {
    Version running;
    std::uint16_t abi_major = 0;
    std::uint16_t abi_minor = 0;
    std::string game_build;
};

enum class Verdict : std::uint8_t { newer, current, mismatched, incompatible, unsafe };

std::optional<Release> parse_release(std::string_view json);
std::optional<Manifest> parse_manifest(std::string_view json);
Verdict judge(const Release& release, const Manifest& manifest, const Host& host) noexcept;
std::string first_bullet(std::string_view notes, std::size_t limit);

}
