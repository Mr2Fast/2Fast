#pragma once

#include "preview/cache.hpp"

#include <filesystem>

namespace fast::preview {

Source game_store(std::filesystem::path plugin_folder);
bool decode_photo(std::uint64_t texture, Frame& frame);

}
