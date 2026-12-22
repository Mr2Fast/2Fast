#pragma once

#include <cstdint>
#include <filesystem>

namespace veyron {
std::filesystem::path settings_path();
bool focused() noexcept;
std::uint64_t now_ms() noexcept;
}
