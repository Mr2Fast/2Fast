#include "install.hpp"

#include <windows.h>
#include <bcrypt.h>

#include <fstream>
#include <vector>

namespace veyron::update {

namespace {

bool all_digits(std::wstring_view text) noexcept
{
    if (text.empty())
        return false;
    for (const wchar_t c : text) {
        if (c < L'0' || c > L'9')
            return false;
    }
    return true;
}

std::wstring_view strip_generation(std::wstring_view stem) noexcept
{
    for (int part = 0; part < 2; ++part) {
        const auto dot = stem.rfind(L'.');
        if (dot == std::wstring_view::npos || !all_digits(stem.substr(dot + 1)))
            return stem;
        stem = stem.substr(0, dot);
    }
    return stem;
}

bool move(const std::filesystem::path& from, const std::filesystem::path& to, DWORD flags = 0) noexcept
{
    return MoveFileExW(from.c_str(), to.c_str(), flags) != 0;
}

}

bool sha256_file(const std::filesystem::path& file, Digest& digest) noexcept
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
        return false;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool done = false;
    if (BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0) {
        try {
            std::ifstream in(file, std::ios::binary);
            std::vector<char> buffer(64 * 1024);
            bool readable = static_cast<bool>(in);
            while (readable) {
                in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
                const auto got = static_cast<ULONG>(in.gcount());
                if (got && BCryptHashData(hash, reinterpret_cast<PUCHAR>(buffer.data()), got, 0) != 0) {
                    readable = false;
                    break;
                }
                if (!in)
                    break;
            }
            done = readable && in.eof() &&
                   BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) == 0;
        } catch (...) {
            done = false;
        }
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return done;
}

std::filesystem::path plugin_source(const std::filesystem::path& module) noexcept
{
    try {
        const auto folder = module.parent_path();
        if (folder.filename() != L".vise-hot")
            return module;
        const auto stem = strip_generation(module.stem().wstring());
        return folder.parent_path() / (std::wstring(stem) + module.extension().wstring());
    } catch (...) {
        return {};
    }
}

std::filesystem::path running_plugin() noexcept
{
    static const wchar_t anchor = 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            &anchor, &module))
        return {};
    try {
        std::wstring name(32768, L'\0');
        const auto count = GetModuleFileNameW(module, name.data(), static_cast<DWORD>(name.size()));
        if (!count || count >= name.size())
            return {};
        name.resize(count);
        return plugin_source(name);
    } catch (...) {
        return {};
    }
}

Applied apply(const std::filesystem::path& download, const Digest& expected, const std::filesystem::path& plugin,
              const std::filesystem::path& backups, std::string_view old_version, std::string& problem) noexcept
{
    std::error_code error;
    Digest actual{};
    if (!sha256_file(download, actual) || actual != expected) {
        std::filesystem::remove(download, error);
        problem = "the downloaded file does not match its checksum";
        return Applied::damaged;
    }
    try {
        std::filesystem::create_directories(backups, error);
        auto backup = backups;
        backup /= L"Veyron-" + std::wstring(old_version.begin(), old_version.end()) + L".asi";

        std::filesystem::remove(backup, error);
        if (!move(plugin, backup, MOVEFILE_REPLACE_EXISTING)) {
            std::filesystem::remove(download, error);
            problem = "could not move the current Veyron.asi aside";
            return Applied::failed;
        }
        if (!move(download, plugin)) {
            move(backup, plugin);
            std::filesystem::remove(download, error);
            problem = "could not put the new Veyron.asi in place";
            return Applied::failed;
        }

        for (std::filesystem::directory_iterator entry(backups, error), end; !error && entry != end;
             entry.increment(error)) {
            std::error_code ignored;
            if (entry->path() != backup)
                std::filesystem::remove(entry->path(), ignored);
        }
        std::filesystem::remove(download.parent_path(), error);
        return Applied::ok;
    } catch (...) {
        problem = "the update could not be installed";
        return Applied::failed;
    }
}

}
