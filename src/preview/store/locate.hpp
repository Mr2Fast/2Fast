#pragma once

#include <filesystem>

namespace veyron::preview {

std::filesystem::path store_under(std::filesystem::path folder) noexcept;
std::filesystem::path find_store(const std::filesystem::path& plugin_folder) noexcept;

}
