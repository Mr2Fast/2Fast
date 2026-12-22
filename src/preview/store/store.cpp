#include "store.hpp"
#include "locate.hpp"
#include "third_party/ttpf/ttpf.h"

#include <windows.h>

#include <string>
#include <utility>

namespace veyron::preview {

namespace {

std::string narrow(const std::wstring& text)
{
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0,
                                           nullptr, nullptr);
    if (length <= 0)
        return {};
    std::string utf8(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), utf8.data(), length, nullptr,
                        nullptr);
    return utf8;
}

std::uint32_t blend(std::uint32_t over, std::uint32_t under, std::uint32_t alpha) noexcept
{
    return (over * alpha + under * (255 - alpha) + 127) / 255;
}

}

bool decode_photo(std::uint64_t texture, Frame& frame)
{
    ttpf::Picture picture;
    std::string problem;
    if (!texture || !ttpf::decode(texture, &picture, 1, &problem))
        return false;
    if (picture.width != static_cast<int>(Frame::width) || picture.height != static_cast<int>(Frame::height) ||
        picture.bgra.size() != static_cast<std::size_t>(Frame::width) * Frame::height)
        return false;

    frame.rgba.resize(picture.bgra.size() * 4);
    for (unsigned y = 0; y < Frame::height; ++y) {
        const std::uint32_t shade = 40 - y / 14;
        for (unsigned x = 0; x < Frame::width; ++x) {
            const std::size_t at = static_cast<std::size_t>(y) * Frame::width + x;
            const std::uint32_t pixel = picture.bgra[at];
            const std::uint32_t alpha = pixel >> 24;
            auto* out = &frame.rgba[at * 4];
            out[0] = static_cast<std::uint8_t>(blend((pixel >> 16) & 255, shade, alpha));
            out[1] = static_cast<std::uint8_t>(blend((pixel >> 8) & 255, shade + 2, alpha));
            out[2] = static_cast<std::uint8_t>(blend(pixel & 255, shade + 10, alpha));
            out[3] = 255;
        }
    }
    return true;
}

Source game_store(std::filesystem::path plugin_folder)
{
    Source source;
    source.open = [folder = std::move(plugin_folder)](std::string& found) {
        const auto store = find_store(folder);
        if (store.empty()) {
            found = "ttdb_ui.ttpf was not found next to the game";
            return false;
        }
        std::string problem;
        if (!ttpf::open(store.wstring(), &problem)) {
            found = "could not read " + narrow(store.wstring()) + (problem.empty() ? "" : " (" + problem + ")");
            return false;
        }
        found = narrow(store.wstring());
        return true;
    };
    source.load = [](std::uint64_t texture, Frame& frame) { return decode_photo(texture, frame); };
    source.close = [] { ttpf::close(); };
    return source;
}

}
