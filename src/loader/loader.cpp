// 2FastLoader.exe — standalone mid-game injector for 2Fast.dll.
//
// Classic LoadLibrary injection, no VISE runtime involved:
//   1. Find the running game process (vodka.exe, tequila.exe or
//      game_scarlett_master.exe, or a pid/exe name you pass).
//   2. VirtualAllocEx a path in the game, WriteProcessMemory the DLL path.
//   3. Resolve LoadLibraryW inside the GAME (kernel32 base + rva) so it is valid
//      in the remote address space regardless of per-process ASLR.
//   4. CreateRemoteThread(LoadLibraryW, path) mid-game. The DLL's DllMain then
//      self-installs its own host and overlay — nothing else is required.
//
// Standalone: the exe carries an embedded copy of 2Fast.dll. With no DLL beside
// the loader the embedded copy is extracted to %TEMP%\2Fast\2Fast.dll. After a
// successful inject the loader waits up to 15s for a fresh line in
// <dll dir>\2fast_selfhost.log, so "injected" is only reported once the menu is
// actually up.
//
// Usage:
//   2FastLoader.exe                  inject, then tail the plugin log live
//   2FastLoader.exe watch            same as a bare run
//   2FastLoader.exe inject           inject and exit once confirmed
//   2FastLoader.exe <pid|name>       inject into a specific process
//   2FastLoader.exe inject <dll>     inject a specific DLL path
//   2FastLoader.exe eject            FreeLibrary the injected 2Fast.dll
//   2FastLoader.exe status           report whether the DLL is loaded
//   2FastLoader.exe --help           this text

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <conio.h>
#include <io.h>
#include <fcntl.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>

namespace {

// Known GTA VI process names; the build has run under these names over time.
const wchar_t* kDefaultTargets[] = {L"vodka.exe", L"tequila.exe", L"game_scarlett_master.exe"};
const wchar_t* kInjectedDll = L"2Fast.dll";

std::wstring GetExeDir()
{
    wchar_t buf[4096] = {};
    const DWORD n = GetModuleFileNameW(nullptr, buf, 4096);
    if (n == 0) return {};
    return std::filesystem::path(buf).parent_path().wstring();
}

bool FileExists(const std::wstring& p)
{
    std::error_code ec;
    return std::filesystem::exists(p, ec) && !std::filesystem::is_directory(p, ec);
}

// Write the embedded plugin to %TEMP%\2Fast\2Fast.dll and return its path.
// Only used when no 2Fast.dll sits beside the loader, so one exe suffices.
std::wstring ExtractEmbeddedDll()
{
    const HMODULE exe = GetModuleHandleW(nullptr);
    const HRSRC res = FindResourceW(exe, MAKEINTRESOURCEW(1), RT_RCDATA);
    if (!res) return {};
    const HGLOBAL data = LoadResource(exe, res);
    if (!data) return {};
    const void* bits = LockResource(data);
    const DWORD size = SizeofResource(exe, res);
    if (!bits || size == 0) return {};
    wchar_t temp[MAX_PATH] = {};
    const DWORD tn = GetTempPathW(MAX_PATH, temp);
    if (tn == 0 || tn >= MAX_PATH) return {};
    std::filesystem::path dir(temp);
    dir /= L"2Fast";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) return {};
    const std::wstring dest = (dir / kInjectedDll).wstring();
    FILE* f = nullptr;
    if (_wfopen_s(&f, dest.c_str(), L"wb") != 0 || !f) return {};
    const size_t written = fwrite(bits, 1, size, f);
    fclose(f);
    if (written != size) return {};
    return dest;
}

// Enumerate process ids + exe names.
std::vector<std::pair<DWORD, std::wstring>> ListProcesses()
{
    std::vector<std::pair<DWORD, std::wstring>> out;
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            out.emplace_back(pe.th32ProcessID, pe.szExeFile);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return out;
}

// Base address of a named module inside the target process. Uses the module list
// so it works cross-process without attaching a debugger.
DWORD64 GetTargetModuleBase(DWORD pid, const std::wstring& moduleName)
{
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    DWORD64 base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, moduleName.c_str()) == 0) {
                base = reinterpret_cast<DWORD64>(me.modBaseAddr);
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

// Convert a wide path to a heap-allocated null-terminated UTF-16 buffer.
wchar_t* ToWAlloc(const std::wstring& s)
{
    wchar_t* buf = new wchar_t[s.size() + 1];
    std::wstring copy = s;
    wmemcpy(buf, copy.c_str(), copy.size() + 1);
    return buf;
}

// Resolve an export's address inside the TARGET by using the loader's export rva
// added to the target's module base. Works even when ASLR gives each process a
// different kernel32 base, because both load the same on-disk kernel32.dll.
DWORD64 ResolveTargetExport(DWORD pid, const std::wstring& module, const char* exportName)
{
    const HMODULE localMod = GetModuleHandleW(module.c_str());
    if (!localMod) return 0;
    const auto localProc = GetProcAddress(localMod, exportName);
    if (!localProc) return 0;
    const auto targetBase = GetTargetModuleBase(pid, module);
    if (targetBase == 0) return 0;
    const auto rva = reinterpret_cast<DWORD64>(localProc) - reinterpret_cast<DWORD64>(localMod);
    return targetBase + rva;
}

// Run one function in the target and wait for it. param is caller-owned memory.
bool RemoteCall(DWORD pid, DWORD64 procAddr, DWORD64 param, DWORD* outExitCode)
{
    const HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProc) return false;
    const HANDLE thread = CreateRemoteThread(hProc, nullptr, 0,
                                             reinterpret_cast<LPTHREAD_START_ROUTINE>(procAddr),
                                             reinterpret_cast<LPVOID>(param), 0, nullptr);
    bool ok = false;
    if (thread) {
        WaitForSingleObject(thread, INFINITE);
        if (outExitCode) {
            DWORD code = 0;
            GetExitCodeThread(thread, &code);
            *outExitCode = code;
        }
        ok = true;
        CloseHandle(thread);
    }
    CloseHandle(hProc);
    return ok;
}

// Find the game process by its window title when no known exe name is running.
DWORD FindGameProcess()
{
    struct FindData { DWORD pid = 0; };
    FindData fd;
    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto* d = reinterpret_cast<FindData*>(lp);
            wchar_t title[256] = {};
            GetWindowTextW(hwnd, title, 256);
            if (wcsstr(title, L"Grand Theft Auto")) {
                DWORD pid = 0;
                GetWindowThreadProcessId(hwnd, &pid);
                d->pid = pid;
                return FALSE; // stop enumeration
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&fd));
    return fd.pid;
}

int DoStatus(DWORD pid)
{
    const DWORD64 base = GetTargetModuleBase(pid, kInjectedDll);
    if (base) {
        std::printf("[2FastLoader] %ls is loaded in pid %lu at 0x%llX\n", kInjectedDll, pid, base);
        return 0;
    }
    std::printf("[2FastLoader] %ls is NOT loaded in pid %lu\n", kInjectedDll, pid);
    return 1;
}

int DoEject(DWORD pid)
{
    const DWORD64 base = GetTargetModuleBase(pid, kInjectedDll);
    if (!base) {
        std::printf("[2FastLoader] %ls not loaded in pid %lu; nothing to eject\n", kInjectedDll, pid);
        return 1;
    }
    const DWORD64 freeLibrary = ResolveTargetExport(pid, L"kernel32.dll", "FreeLibrary");
    if (!freeLibrary) {
        std::printf("[2FastLoader] could not resolve FreeLibrary in pid %lu\n", pid);
        return 1;
    }
    DWORD exitCode = 0;
    if (!RemoteCall(pid, freeLibrary, base, &exitCode)) {
        std::printf("[2FastLoader] CreateRemoteThread(FreeLibrary) failed (%lu)\n", GetLastError());
        return 1;
    }
    std::printf("[2FastLoader] ejected %ls from pid %lu (FreeLibrary=0x%llX, ret=%lu)\n",
                kInjectedDll, pid, freeLibrary, exitCode);
    return 0;
}

// The plugin's worker appends its boot line to <dll dir>\2fast_selfhost.log.
// Waiting for a fresh write proves the DLL actually came up inside the game.
bool WaitForBootLog(const std::wstring& dllPath)
{
    const std::wstring logPath =
        (std::filesystem::path(dllPath).parent_path() / L"2fast_selfhost.log").wstring();
    WIN32_FILE_ATTRIBUTE_DATA before{};
    const bool had = GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &before);
    const ULONGLONG oldLen = had
        ? ((ULONGLONG)before.nFileSizeHigh << 32) | before.nFileSizeLow : 0ULL;
    const FILETIME oldTime = had ? before.ftLastWriteTime : FILETIME{};
    for (int i = 0; i < 60; ++i) {
        Sleep(250);
        WIN32_FILE_ATTRIBUTE_DATA now{};
        if (!GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &now)) continue;
        const ULONGLONG len = ((ULONGLONG)now.nFileSizeHigh << 32) | now.nFileSizeLow;
        if (!had || len != oldLen || CompareFileTime(&now.ftLastWriteTime, &oldTime) > 0)
            return true;
    }
    return false;
}

int DoInject(DWORD pid, const std::wstring& dllPath)
{
    if (!FileExists(dllPath)) {
        std::printf("[2FastLoader] DLL not found: %ls\n", dllPath.c_str());
        return 1;
    }

    const HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProc) {
        std::printf("[2FastLoader] OpenProcess(%lu) failed (%lu); try running as admin\n",
                    pid, GetLastError());
        return 1;
    }

    // If already loaded, do nothing (idempotent).
    if (GetTargetModuleBase(pid, kInjectedDll) != 0) {
        std::printf("[2FastLoader] %ls already loaded in pid %lu\n", kInjectedDll, pid);
        CloseHandle(hProc);
        return 0;
    }

    // Resolve LoadLibraryW inside the game (rva trick, ASLR-safe).
    const DWORD64 loadLibrary = ResolveTargetExport(pid, L"kernel32.dll", "LoadLibraryW");
    if (!loadLibrary) {
        std::printf("[2FastLoader] could not resolve LoadLibraryW in pid %lu\n", pid);
        CloseHandle(hProc);
        return 1;
    }

    // Allocate room for the wide path in the game and write it.
    const std::wstring wpath = dllPath;
    const SIZE_T pathBytes = (wpath.size() + 1) * sizeof(wchar_t);
    void* remote = VirtualAllocEx(hProc, nullptr, pathBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) {
        std::printf("[2FastLoader] VirtualAllocEx failed (%lu)\n", GetLastError());
        CloseHandle(hProc);
        return 1;
    }
    wchar_t* payload = ToWAlloc(wpath);
    if (!WriteProcessMemory(hProc, remote, payload, pathBytes, nullptr)) {
        std::printf("[2FastLoader] WriteProcessMemory failed (%lu)\n", GetLastError());
        delete[] payload;
        VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 1;
    }

    // Fire LoadLibraryW in the game.
    const HANDLE thread = CreateRemoteThread(hProc, nullptr, 0,
                                             reinterpret_cast<LPTHREAD_START_ROUTINE>(loadLibrary),
                                             remote, 0, nullptr);
    if (!thread) {
        std::printf("[2FastLoader] CreateRemoteThread failed (%lu)\n", GetLastError());
        delete[] payload;
        VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 1;
    }
    WaitForSingleObject(thread, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeThread(thread, &exitCode);
    CloseHandle(thread);

    delete[] payload;
    VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);
    CloseHandle(hProc);

    if (exitCode == 0) {
        std::printf("[2FastLoader] LoadLibraryW returned 0 (DLL load failed)\n");
        return 1;
    }
    std::printf("[2FastLoader] injected %ls into pid %lu (LoadLibrary=0x%llX)\n",
                kInjectedDll, pid, static_cast<DWORD64>(exitCode));
    if (!WaitForBootLog(dllPath)) {
        std::printf("[2FastLoader] injected, but no fresh boot log within 15s; menu may not be up\n");
        return 2;
    }
    std::printf("[2FastLoader] boot log confirmed - the menu is up\n");
    return 0;
}

// Tail the plugin log without pinning it. The CRT's _wfopen(L"rb") keeps the
// file open without write sharing, so every plugin fopen("ab") fails silently
// while we watch and the log looks frozen. Open via CreateFileW with read,
// write and delete sharing, then wrap the handle in a FILE* so the fread-based
// tail loop stays untouched.
FILE* OpenTailShared(const std::wstring& path)
{
    const HANDLE handle = CreateFileW(path.c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return nullptr;
    const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_RDONLY);
    if (fd < 0) {
        CloseHandle(handle);
        return nullptr;
    }
    return _fdopen(fd, "rb");
}

// Watch mode: inject (or reuse the running injection), then stream the plugin
// log live until the game exits or the window is closed.
int DoWatch(DWORD pid, const std::wstring& dllPath)
{
    const int injected = DoInject(pid, dllPath);
    if (injected != 0)
        std::printf("[2FastLoader] injection status %d; tailing the log anyway\n", injected);

    const std::wstring logPath =
        (std::filesystem::path(dllPath).parent_path() / L"2fast_selfhost.log").wstring();
    FILE* f = OpenTailShared(logPath);
    if (f) {
        fseek(f, 0, SEEK_END);
        std::printf("[2FastLoader] tailing %ls (keep this window open; close it to stop)\n",
                    logPath.c_str());
    } else {
        std::printf("[2FastLoader] waiting for %ls to appear ...\n", logPath.c_str());
    }

    char buffer[4096];
    for (;;) {
        bool alive = false;
        for (const auto& entry : ListProcesses())
            if (entry.first == pid) { alive = true; break; }
        if (!alive) {
            std::printf("\n[2FastLoader] game process exited\n");
            break;
        }
        if (!f && FileExists(logPath))
            f = OpenTailShared(logPath);
        if (f) {
            clearerr(f);
            const size_t got = fread(buffer, 1, sizeof(buffer), f);
            if (got)
                fwrite(buffer, 1, got, stdout);
        }
        fflush(stdout);
        Sleep(300);
    }
    if (f) fclose(f);
    return 0;
}

void PrintUsage()
{
    std::printf("2FastLoader — inject 2Fast.dll into the running game mid-game\n\n"
                "  2FastLoader.exe                inject and tail the plugin log live\n"
                "  2FastLoader.exe watch          same as a bare run\n"
                "  2FastLoader.exe inject         inject and exit when done\n"
                "  2FastLoader.exe <pid|name>     inject into a specific process\n"
                "  2FastLoader.exe inject <dll>   inject a specific DLL path\n"
                "  2FastLoader.exe eject          unload the injected DLL\n"
                "  2FastLoader.exe status         report load state\n");
}

// When a human runs the exe bare (no arguments), keep the console open so the
// result can actually be read. Scripted runs with arguments skip the pause.
void PauseIfInteractive(int argc)
{
    if (argc > 1)
        return;
    std::printf("\nPress any key to close this window...\n");
    std::fflush(stdout);
    _getch();
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    std::wstring command = argc > 1 ? argv[1] : L"watch";
    std::wstring arg2 = argc > 2 ? argv[2] : L"";

    if (command == L"--help" || command == L"-h" || command == L"help") {
        PrintUsage();
        return 0;
    }

    // Default DLL: 2Fast.dll beside the loader; the embedded copy is the fallback.
    std::wstring dllPath = (std::filesystem::path(GetExeDir()) / kInjectedDll).wstring();
    bool defaultPath = true;

    // Determine the target pid.
    DWORD pid = 0;
    std::wstring target;

    if (command == L"inject" || command == L"eject" || command == L"status" || command == L"watch") {
        // Bare command -> default game; optional explicit pid/name in arg2.
        target = arg2;
    } else {
        // First arg is a direct target (pid or exe name); default action = inject.
        target = command;
        command = L"inject";
        dllPath = arg2.empty() ? dllPath : arg2;
        defaultPath = arg2.empty();
    }

    // Resolve target to a pid.
    if (!target.empty()) {
        bool numeric = true;
        for (wchar_t c : target) if (c < L'0' || c > L'9') { numeric = false; break; }
        if (numeric) {
            pid = static_cast<DWORD>(std::wcstoul(target.c_str(), nullptr, 10));
        } else {
            for (const auto& [p, name] : ListProcesses()) {
                if (_wcsicmp(name.c_str(), target.c_str()) == 0) { pid = p; break; }
            }
            if (pid == 0) pid = FindGameProcess();
        }
    } else {
        // Default: try each known game name, then fall back to the window title.
        for (const wchar_t* candidate : kDefaultTargets) {
            for (const auto& [p, name] : ListProcesses()) {
                if (_wcsicmp(name.c_str(), candidate) == 0) { pid = p; break; }
            }
            if (pid != 0) break;
        }
        if (pid == 0) pid = FindGameProcess();
    }

    if (pid == 0) {
        std::printf("[2FastLoader] no game process found (looked for ");
        const size_t target_count = sizeof(kDefaultTargets) / sizeof(kDefaultTargets[0]);
        for (size_t i = 0; i < target_count; ++i)
            std::printf("%ls%ls", i == 0 ? L"" : (i + 1 == target_count ? L" or " : L", "),
                        kDefaultTargets[i]);
        std::printf(")\n");
        PauseIfInteractive(argc);
        return 1;
    }

    if (command == L"status") {
        const int code = DoStatus(pid);
        PauseIfInteractive(argc);
        return code;
    }
    if (command == L"eject") {
        const int code = DoEject(pid);
        PauseIfInteractive(argc);
        return code;
    }
    if (defaultPath && !FileExists(dllPath)) {
        const std::wstring extracted = ExtractEmbeddedDll();
        if (extracted.empty()) {
            std::printf("[2FastLoader] no 2Fast.dll beside the loader and no embedded copy found\n");
            PauseIfInteractive(argc);
            return 1;
        }
        dllPath = extracted;
        std::printf("[2FastLoader] no 2Fast.dll beside the loader; using the embedded copy at %ls\n",
                    dllPath.c_str());
    }
    const int code = command == L"watch" ? DoWatch(pid, dllPath) : DoInject(pid, dllPath);
    PauseIfInteractive(argc);
    return code;
}