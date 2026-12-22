#include "dump.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fast::dump {

namespace {

constexpr int max_depth = 6;

std::filesystem::path exe_directory() noexcept
{
    wchar_t buffer[MAX_PATH]{};
    const DWORD count = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return count ? std::filesystem::path(buffer).parent_path() : std::filesystem::path();
}

std::filesystem::path module_directory() noexcept
{
    static char anchor = 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            &anchor, &module))
        return {};
    wchar_t buffer[MAX_PATH]{};
    const DWORD count = GetModuleFileNameW(module, buffer, MAX_PATH);
    return count ? std::filesystem::path(buffer).parent_path() : std::filesystem::path();
}

std::filesystem::path env_path(const wchar_t* name) noexcept
{
    wchar_t buffer[512]{};
    const DWORD count = GetEnvironmentVariableW(name, buffer, 512);
    if (!count || count >= 512)
        return {};
    return std::filesystem::path(buffer);
}

void add_root(std::vector<std::filesystem::path>& roots, const std::filesystem::path& path) noexcept
{
    if (!path.empty())
        roots.push_back(path);
}

std::vector<std::filesystem::path> roots() noexcept
{
    std::vector<std::filesystem::path> result;
    add_root(result, exe_directory());
    const auto module = module_directory();
    add_root(result, module);
    add_root(result, module.parent_path());
    for (const wchar_t* variable : {L"APPDATA", L"LOCALAPPDATA"}) {
        const auto base = env_path(variable);
        if (base.empty())
            continue;
        for (const wchar_t* name : {L"fastermp", L"sixm", L"sixm-host", L"larp", L"Larp", L"2Fast"})
            add_root(result, base / name);
    }
    return result;
}

void scan(const std::filesystem::path& root, std::vector<std::filesystem::path>& found, int depth) noexcept
{
    if (depth > max_depth)
        return;
    std::error_code error;
    if (std::filesystem::exists(root / "resource.toml", error)) {
        found.push_back(root);
        return;
    }
    std::filesystem::directory_iterator iterator(root, error);
    if (error)
        return;
    for (const auto& entry : iterator) {
        if (entry.is_directory())
            scan(entry.path(), found, depth + 1);
    }
}

unsigned count_files(const std::filesystem::path& directory) noexcept
{
    unsigned count = 0;
    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(directory, error);
    if (error)
        return 0;
    for (const auto& entry : iterator) {
        if (entry.is_regular_file())
            ++count;
    }
    return count;
}

std::filesystem::path choose_destination() noexcept
{
    std::error_code error;
    const auto game = exe_directory();
    if (!game.empty()) {
        const auto candidate = game / "2Fast-server-dump";
        std::filesystem::create_directories(candidate, error);
        if (!error)
            return candidate;
    }
    const auto appdata = env_path(L"APPDATA");
    if (!appdata.empty()) {
        const auto candidate = appdata / "2Fast" / "server-dump";
        std::filesystem::create_directories(candidate, error);
        if (!error)
            return candidate;
    }
    return {};
}

}

Report run(vise::Host host) noexcept
{
    Report report;
    try {
        const auto destination = choose_destination();
        if (destination.empty()) {
            host.log(VISE_LOG_WARN, "2Fast: dump failed, no writable folder found");
            return report;
        }

        std::vector<std::filesystem::path> found;
        for (const auto& root : roots())
            scan(root, found, 0);
        std::sort(found.begin(), found.end());
        found.erase(std::unique(found.begin(), found.end()), found.end());

        unsigned files = 0;
        std::string manifest = "2Fast server dump\n";
        for (const auto& resource : found) {
            const auto name = resource.filename().string();
            if (name.empty())
                continue;
            const auto target = destination / name;
            std::error_code error;
            std::filesystem::remove_all(target, error);
            std::filesystem::copy(resource, target, std::filesystem::copy_options::recursive, error);
            if (error)
                continue;
            files += count_files(target);
            ++report.resources;
            manifest += "resource: " + name + "\n";
        }

        report.files = files;
        report.done = true;
        report.empty = report.resources == 0;
        std::snprintf(report.folder, sizeof(report.folder), "%s", destination.string().c_str());

        std::ofstream manifest_file(destination / "dump-manifest.txt", std::ios::trunc);
        if (manifest_file)
            manifest_file << manifest;

        if (report.empty) {
            host.log(VISE_LOG_INFO, "2Fast: server dump found no resources");
        } else {
            char message[128];
            std::snprintf(message, sizeof(message), "2Fast: server dump copied %u resources, %u files",
                          report.resources, report.files);
            host.log(VISE_LOG_INFO, message);
        }
    } catch (...) {
        host.log(VISE_LOG_WARN, "2Fast: dump failed with an unexpected error");
        report.done = false;
    }
    return report;
}

}