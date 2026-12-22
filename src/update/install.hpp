#pragma once

#include "release.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace veyron::update {

enum class Applied : std::uint8_t { ok, damaged, failed };

bool sha256_file(const std::filesystem::path& file, Digest& digest) noexcept;
std::filesystem::path plugin_source(const std::filesystem::path& module) noexcept;
std::filesystem::path running_plugin() noexcept;
Applied apply(const std::filesystem::path& download, const Digest& expected, const std::filesystem::path& plugin,
              const std::filesystem::path& backups, std::string_view old_version, std::string& problem) noexcept;

}
