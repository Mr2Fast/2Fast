#include "locate.hpp"

#include <windows.h>

#include <fstream>
#include <string>

namespace veyron::preview {

namespace {

std::wstring environment(const wchar_t* name)
{
    const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size || size > 32768)
        return {};
    std::wstring value(size, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, value.data(), size);
    if (length >= size)
        return {};
    value.resize(length);
    return value;
}

std::wstring widen(const std::string& text)
{
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                                           nullptr, 0);
    if (length <= 0)
        return {};
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), wide.data(),
                        length);
    return wide;
}

std::filesystem::path vodka_game_folder()
{
    const auto roaming = environment(L"APPDATA");
    if (roaming.empty())
        return {};
    std::ifstream file(std::filesystem::path(roaming) / L"app.skuza.vodka" / L"launcher-config.json",
                       std::ios::binary);
    if (!file)
        return {};
    std::string text(65536, '\0');
    file.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(file.gcount()));

    auto at = text.find("\"gameDir\"");
    if (at == std::string::npos || (at = text.find(':', at + 9)) == std::string::npos)
        return {};
    at = text.find_first_not_of(" \t\r\n", at + 1);
    if (at == std::string::npos || text[at] != '"')
        return {};
    std::string folder;
    for (++at; at < text.size() && text[at] != '"'; ++at) {
        if (text[at] == '\\' && (++at == text.size() || (text[at] != '\\' && text[at] != '/')))
            return {};
        folder += text[at];
    }
    if (at == text.size() || folder.empty())
        return {};
    return widen(folder);
}

std::filesystem::path executable_folder()
{
    std::wstring name(32768, L'\0');
    const auto count = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
    if (!count || count >= name.size())
        return {};
    name.resize(count);
    return std::filesystem::path(name).parent_path();
}

}

std::filesystem::path store_under(std::filesystem::path folder) noexcept
{
    try {
        for (int level = 0; level < 5 && !folder.empty(); ++level) {
            const auto store = folder / L"data" / L"ttdb" / L"ui" / L"ttdb_ui.ttpf";
            std::error_code error;
            if (std::filesystem::is_regular_file(store, error))
                return store;
            auto parent = folder.parent_path();
            if (parent == folder)
                break;
            folder = std::move(parent);
        }
    } catch (...) {
    }
    return {};
}

std::filesystem::path find_store(const std::filesystem::path& plugin_folder) noexcept
{
    try {
        if (const auto chosen = environment(L"VISE_GAME_DIR"); !chosen.empty())
            return store_under(chosen);
        for (const auto& folder : {plugin_folder, executable_folder(), vodka_game_folder()}) {
            if (auto store = store_under(folder); !store.empty())
                return store;
        }
        std::error_code error;
        return store_under(std::filesystem::current_path(error));
    } catch (...) {
        return {};
    }
}

}
