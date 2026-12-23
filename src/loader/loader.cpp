// 2FastLoader.exe — on-demand injector for the 2Fast VISE plugin.
//
// VISE only loads a native plugin live through its directory watch
// (enable_plugin_watch = true in vise.ini). This tool stages 2Fast.asi into
// the watched plugins folder so the running game picks it up without a
// restart, and can eject it or report VISE core status. It talks to the game
// process directly (no VISE SDK linkage) by resolving vise_core.dll exports
// from the on-disk PE and calling them via CreateRemoteThread.
//
// Run it next to vise_core.dll, or from anywhere: without one beside the exe it
// falls back to the AmericasLauncher VISE release root.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>

namespace {

// Mirrors vise_core_status_info_t (core_runtime.h). Must stay 40 bytes.
struct ViseStatus {
    std::uint32_t size;
    std::int32_t state;
    std::uint32_t loaded_plugins;
    std::uint32_t failed_plugins;
    std::uint64_t matched_image_base;
    std::uint64_t tick_count;
    std::uint32_t luau_watch_active;
    std::uint32_t reserved;
};
static_assert(sizeof(ViseStatus) == 40, "vise_core_status_info_t layout changed");

const char* StateName(std::int32_t s) {
    switch (s) {
        case 0: return "STOPPED";
        case 1: return "WAITING_FOR_IMAGE";
        case 2: return "ACTIVE";
        case 3: return "FAILED";
        default: return "UNKNOWN";
    }
}

std::string WtoA(const std::wstring& w) {
    if (w.empty()) return {};
    int n = ::WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s(static_cast<size_t>(n), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring GetExeDir() {
    wchar_t buf[4096];
    DWORD n = ::GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(4096));
    if (n == 0) return {};
    return std::filesystem::path(buf).parent_path().wstring();
}

bool FileExists(const std::wstring& p) {
    std::error_code ec;
    return std::filesystem::exists(p, ec) && !std::filesystem::is_directory(p, ec);
}

// The loader normally lives next to vise_core.dll (the VISE release root). When
// it is run from anywhere else - e.g. D:\cheeze\2Fast - fall back to the
// AmericasLauncher VISE release root so it keeps working from any folder.
std::filesystem::path ResolveRoot() {
    std::filesystem::path root = std::wstring(GetExeDir());
    if (FileExists((root / L"vise_core.dll").wstring()))
        return root;
    if (const wchar_t* local = ::_wgetenv(L"LOCALAPPDATA")) {
        std::filesystem::path fallback = std::filesystem::path(local) /
                                         L"AmericasLauncher" / L"sources" / L"vodka" / L"target" / L"release";
        if (FileExists((fallback / L"vise_core.dll").wstring())) {
            std::printf("[2FastLoader] not next to VISE; using release root: %s\n", WtoA(fallback.wstring()).c_str());
            return fallback;
        }
    }
    return root;
}

// Resolve an export RVA from the on-disk PE (no LoadLibrary side effects).
bool FindExportRva(const std::wstring& dllPath, const char* name, std::uint32_t* outRva) {
    HANDLE h = ::CreateFileW(dllPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!::GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 0x40000000) {
        ::CloseHandle(h);
        return false;
    }
    std::vector<unsigned char> buf(static_cast<size_t>(sz.QuadPart));
    DWORD read = 0;
    if (!::ReadFile(h, buf.data(), static_cast<DWORD>(sz.QuadPart), &read, nullptr) ||
        read != static_cast<DWORD>(sz.QuadPart)) {
        ::CloseHandle(h);
        return false;
    }
    ::CloseHandle(h);

    const unsigned char* base = buf.data();
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    if (nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;

    const auto& expDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (expDir.VirtualAddress == 0 || expDir.Size == 0) return false;

    auto rvaToOffset = [&](std::uint32_t rva) -> std::uint32_t {
        const auto* sections = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            const auto& s = sections[i];
            const DWORD span = s.Misc.VirtualSize > s.SizeOfRawData ? s.Misc.VirtualSize : s.SizeOfRawData;
            if (rva >= s.VirtualAddress && rva < s.VirtualAddress + span)
                return rva - s.VirtualAddress + s.PointerToRawData;
        }
        return 0;
    };

    const std::uint32_t expOff = rvaToOffset(expDir.VirtualAddress);
    if (!expOff) return false;
    const auto* exp = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + expOff);
    const std::uint32_t namePtrOff = rvaToOffset(exp->AddressOfNames);
    const std::uint32_t addrOff = rvaToOffset(exp->AddressOfFunctions);
    const std::uint32_t ordOff = rvaToOffset(exp->AddressOfNameOrdinals);
    if (!namePtrOff || !addrOff || !ordOff) return false;

    for (DWORD i = 0; i < exp->NumberOfNames; ++i) {
        std::uint32_t nameRva = 0;
        std::memcpy(&nameRva, base + namePtrOff + i * 4, sizeof(nameRva));
        const std::uint32_t nameOff = rvaToOffset(nameRva);
        if (!nameOff) continue;
        if (std::strcmp(reinterpret_cast<const char*>(base + nameOff), name) == 0) {
            WORD ordinal = 0;
            std::memcpy(&ordinal, base + ordOff + i * 2, sizeof(ordinal));
            const std::uint32_t idx =
                static_cast<std::uint32_t>(static_cast<long>(ordinal) - static_cast<long>(exp->Base));
            std::uint32_t funcRva = 0;
            std::memcpy(&funcRva, base + addrOff + idx * 4, sizeof(funcRva));
            *outRva = funcRva;
            return true;
        }
    }
    return false;
}

struct Target {
    DWORD pid = 0;
    std::uintptr_t viseBase = 0;
    std::wstring procName;
};

// Find the process hosting vise_core.dll; prefer game_scarlett_master.exe.
bool FindTarget(Target* out) {
    bool found = false;
    Target best{};
    HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{sizeof(pe)};
    for (BOOL ok = ::Process32FirstW(snap, &pe); ok; ok = ::Process32NextW(snap, &pe)) {
        const DWORD pid = pe.th32ProcessID;
        HANDLE msnap = ::CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (msnap == INVALID_HANDLE_VALUE) continue;
        MODULEENTRY32W me{sizeof(me)};
        for (BOOL ok2 = ::Module32FirstW(msnap, &me); ok2; ok2 = ::Module32NextW(msnap, &me)) {
            if (::lstrcmpiW(me.szModule, L"vise_core.dll") == 0) {
                Target t;
                t.pid = pid;
                t.viseBase = reinterpret_cast<std::uintptr_t>(me.modBaseAddr);
                t.procName = pe.szExeFile;
                if (!found || ::lstrcmpiW(pe.szExeFile, L"game_scarlett_master.exe") == 0) {
                    best = t;
                    found = true;
                }
                break;
            }
        }
        ::CloseHandle(msnap);
    }
    ::CloseHandle(snap);
    if (found) {
        *out = best;
        return true;
    }
    return false;
}

HANDLE OpenTarget(DWORD pid) {
    HANDLE h = ::OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (h) return h;
    const DWORD desired = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE |
                          PROCESS_VM_READ | PROCESS_QUERY_INFORMATION | SYNCHRONIZE;
    return ::OpenProcess(desired, FALSE, pid);
}

// ---- remote calls (x64: single calling convention, arg via RCX) ----

bool CallGetStatus(HANDLE hProc, std::uintptr_t func, ViseStatus* out) {
    LPVOID remote = ::VirtualAllocEx(hProc, nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) return false;
    ViseStatus in{};
    in.size = sizeof(ViseStatus); // request the full struct
    if (!::WriteProcessMemory(hProc, remote, &in, sizeof(in), nullptr)) {
        ::VirtualFree(remote, 0, MEM_RELEASE);
        return false;
    }
    HANDLE th = ::CreateRemoteThread(hProc, nullptr, 0,
                                     reinterpret_cast<LPTHREAD_START_ROUTINE>(func), remote, 0, nullptr);
    if (!th) {
        ::VirtualFree(remote, 0, MEM_RELEASE);
        return false;
    }
    ::WaitForSingleObject(th, 8000);
    DWORD ec = 0;
    ::GetExitCodeThread(th, &ec);
    ::CloseHandle(th);
    if (ec != 1) {
        ::VirtualFree(remote, 0, MEM_RELEASE);
        return false;
    }
    ViseStatus got{};
    ::ReadProcessMemory(hProc, remote, &got, sizeof(got), nullptr);
    ::VirtualFree(remote, 0, MEM_RELEASE);
    *out = got;
    return true;
}

bool CallReloadPlugin(HANDLE hProc, std::uintptr_t func, const char* name) {
    const SIZE_T len = std::strlen(name) + 1;
    LPVOID remote = ::VirtualAllocEx(hProc, nullptr, len, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) return false;
    ::WriteProcessMemory(hProc, remote, name, len, nullptr);
    HANDLE th = ::CreateRemoteThread(hProc, nullptr, 0,
                                     reinterpret_cast<LPTHREAD_START_ROUTINE>(func), remote, 0, nullptr);
    if (!th) {
        ::VirtualFree(remote, 0, MEM_RELEASE);
        return false;
    }
    ::WaitForSingleObject(th, 8000);
    DWORD ec = 0;
    ::GetExitCodeThread(th, &ec);
    ::CloseHandle(th);
    ::VirtualFree(remote, 0, MEM_RELEASE);
    return ec == 1; // 1 = queued
}

bool CallReloadableCount(HANDLE hProc, std::uintptr_t func, std::uint32_t* out) {
    HANDLE th = ::CreateRemoteThread(hProc, nullptr, 0,
                                     reinterpret_cast<LPTHREAD_START_ROUTINE>(func), nullptr, 0, nullptr);
    if (!th) return false;
    ::WaitForSingleObject(th, 8000);
    DWORD ec = 0;
    ::GetExitCodeThread(th, &ec);
    ::CloseHandle(th);
    *out = ec;
    return true;
}

// ---- vise.ini enable_plugin_watch check ----

bool WatchEnabled(const std::wstring& viseIni) {
    std::ifstream f(viseIni);
    if (!f) return false;
    std::string line;
    bool inVise = false;
    while (std::getline(f, line)) {
        const size_t a = line.find_first_not_of(" \t");
        if (a == std::string::npos) continue;
        const size_t b = line.find_last_not_of(" \t\r");
        line = line.substr(a, b - a + 1);
        if (line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[') {
            inVise = (line.size() >= 6 && line.compare(0, 6, "[vise]") == 0);
            continue;
        }
        if (!inVise) continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        auto trim = [](std::string& s) {
            const size_t x = s.find_first_not_of(" \t");
            const size_t y = s.find_last_not_of(" \t");
            s = (x == std::string::npos) ? std::string() : s.substr(x, y - x + 1);
        };
        trim(key);
        trim(val);
        std::transform(val.begin(), val.end(), val.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (key == "enable_plugin_watch")
            return val == "true" || val == "1" || val == "yes" || val == "on";
    }
    return false;
}

void PrintUsage() {
    std::printf(
        "2FastLoader - inject 2Fast into the running game on demand.\n"
        "\n"
        "Usage:\n"
        "  2FastLoader.exe [inject] [source.asi]   stage 2Fast.asi into plugins\\ (watch loads it)\n"
        "  2FastLoader.exe eject                    move plugins\\2Fast.asi back to plugins\\.disabled\\\n"
        "  2FastLoader.exe status                   report VISE core status + 2Fast file state\n"
        "  2FastLoader.exe --help                   show this\n"
        "\n"
        "Run it next to vise_core.dll, or from anywhere: without one beside the\n"
        "exe it falls back to the AmericasLauncher VISE release root.\n"
        "Live injection needs enable_plugin_watch = true in vise.ini.\n");
}

int DoInject(const std::filesystem::path& root, const std::wstring& sourceAsi) {
    const auto pluginsDir = root / L"plugins";
    const auto disabledDir = pluginsDir / L".disabled";
    const auto liveAsi = pluginsDir / L"2Fast.asi";
    const auto stagedAsi = disabledDir / L"2Fast.asi";
    const auto viseIni = root / L"vise.ini";
    const auto viseCore = root / L"vise_core.dll";

    std::error_code ec;
    std::filesystem::create_directories(disabledDir, ec);

    std::wstring src = sourceAsi.empty() ? stagedAsi.wstring() : sourceAsi;
    if (!FileExists(src)) {
        std::printf("[2FastLoader] source not found: %s\n", WtoA(src).c_str());
        std::printf("           build 2Fast.asi or pass a path: 2FastLoader.exe inject <path>\n");
        return 1;
    }

    Target t;
    const bool gameRunning = FindTarget(&t);

    if (!::CopyFileW(src.c_str(), liveAsi.c_str(), FALSE)) {
        std::printf("[2FastLoader] copy failed (%lu).\n", ::GetLastError());
        return 1;
    }
    std::printf("[2FastLoader] staged 2Fast.asi -> plugins\\2Fast.asi\n");

    if (!gameRunning) {
        std::printf("[2FastLoader] game isn't running; 2Fast will load when it starts.\n");
        return 0;
    }
    std::printf("[2FastLoader] game pid %lu (%s), vise_core at 0x%llX\n", t.pid,
                WtoA(t.procName).c_str(), static_cast<unsigned long long>(t.viseBase));

    const bool watch = WatchEnabled(viseIni);
    if (!watch) {
        std::printf("[2FastLoader] WARNING: enable_plugin_watch is not true in vise.ini.\n"
                    "                    Add 'enable_plugin_watch = true' under [vise] and restart the\n"
                    "                    game, otherwise dropped plugins won't load live.\n");
    }

    std::uint32_t statusRva = 0;
    FindExportRva(viseCore.wstring(), "vise_core_get_status", &statusRva);

    HANDLE hProc = OpenTarget(t.pid);
    if (!hProc) {
        std::printf("[2FastLoader] copied, but couldn't open the game process to verify.\n");
        return 0;
    }

    // Give the watch time to settle (300ms) and load the plugin.
    ::Sleep(1500);

    if (statusRva) {
        ViseStatus st{};
        if (CallGetStatus(hProc, t.viseBase + statusRva, &st)) {
            std::printf("[2FastLoader] VISE state=%s loaded=%u failed=%u ticks=%llu\n",
                        StateName(st.state), st.loaded_plugins, st.failed_plugins,
                        static_cast<unsigned long long>(st.tick_count));
        } else {
            std::printf("[2FastLoader] get_status call failed.\n");
        }
    }
    ::CloseHandle(hProc);
    std::printf("[2FastLoader] done. Open the in-game menu to confirm 2Fast.\n");
    return 0;
}

int DoEject(const std::filesystem::path& root) {
    const auto pluginsDir = root / L"plugins";
    const auto disabledDir = pluginsDir / L".disabled";
    const auto liveAsi = pluginsDir / L"2Fast.asi";
    const auto stagedAsi = disabledDir / L"2Fast.asi";

    std::error_code ec;
    std::filesystem::create_directories(disabledDir, ec);

    if (!FileExists(liveAsi)) {
        std::printf("[2FastLoader] 2Fast.asi isn't in plugins\\ - already ejected (or never injected).\n");
        return 0;
    }
    if (!::MoveFileExW(liveAsi.c_str(), stagedAsi.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        std::printf("[2FastLoader] move failed (%lu).\n", ::GetLastError());
        return 1;
    }
    std::printf("[2FastLoader] ejected: plugins\\2Fast.asi -> plugins\\.disabled\\2Fast.asi\n");
    std::printf("[2FastLoader] note: it stays loaded until you restart the game; it won't auto-load next boot.\n");
    return 0;
}

int DoStatus(const std::filesystem::path& root) {
    const auto pluginsDir = root / L"plugins";
    const auto liveAsi = pluginsDir / L"2Fast.asi";
    const auto stagedAsi = pluginsDir / L".disabled" / L"2Fast.asi";
    const auto viseCore = root / L"vise_core.dll";
    const auto viseIni = root / L"vise.ini";

    std::printf("[2FastLoader] 2Fast.asi: %s\n",
                FileExists(liveAsi)   ? "in plugins\\ (live)"
                : FileExists(stagedAsi) ? "in plugins\\.disabled\\ (staged/off)"
                                        : "not found");
    std::printf("[2FastLoader] enable_plugin_watch: %s\n", WatchEnabled(viseIni) ? "true" : "not enabled");

    Target t;
    if (!FindTarget(&t)) {
        std::printf("[2FastLoader] game isn't running (no process hosts vise_core.dll).\n");
        return 0;
    }
    std::printf("[2FastLoader] game pid %lu (%s)\n", t.pid, WtoA(t.procName).c_str());

    std::uint32_t statusRva = 0, countRva = 0;
    FindExportRva(viseCore.wstring(), "vise_core_get_status", &statusRva);
    FindExportRva(viseCore.wstring(), "vise_core_get_reloadable_plugin_count", &countRva);

    HANDLE hProc = OpenTarget(t.pid);
    if (!hProc) {
        std::printf("[2FastLoader] couldn't open the process.\n");
        return 1;
    }

    if (statusRva) {
        ViseStatus st{};
        if (CallGetStatus(hProc, t.viseBase + statusRva, &st)) {
            std::printf("[2FastLoader] VISE state=%s loaded=%u failed=%u image_base=0x%llX ticks=%llu luau_watch=%u\n",
                        StateName(st.state), st.loaded_plugins, st.failed_plugins,
                        static_cast<unsigned long long>(st.matched_image_base),
                        static_cast<unsigned long long>(st.tick_count), st.luau_watch_active);
        } else {
            std::printf("[2FastLoader] get_status failed.\n");
        }
    }
    if (countRva) {
        std::uint32_t n = 0;
        if (CallReloadableCount(hProc, t.viseBase + countRva, &n))
            std::printf("[2FastLoader] reloadable plugins: %u\n", n);
    }
    ::CloseHandle(hProc);
    return 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    const std::filesystem::path root = ResolveRoot();
    std::wstring command = argc > 1 ? argv[1] : L"inject";
    std::wstring sourceAsi = argc > 2 ? argv[2] : L"";

    if (command == L"--help" || command == L"-h" || command == L"help") {
        PrintUsage();
        return 0;
    }
    if (command == L"status") return DoStatus(root);
    if (command == L"eject") return DoEject(root);
    if (command == L"inject") return DoInject(root, sourceAsi);
    if (FileExists(command)) return DoInject(root, command);

    std::printf("[2FastLoader] unknown command: %s\n", WtoA(command).c_str());
    PrintUsage();
    return 1;
}