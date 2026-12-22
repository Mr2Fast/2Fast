#include "platform.hpp"

#include <windows.h>

namespace veyron {

std::filesystem::path settings_path()
{
    static const wchar_t anchor = 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            &anchor, &module))
        return {};
    std::wstring name(32768, L'\0');
    const auto count = GetModuleFileNameW(module, name.data(), static_cast<DWORD>(name.size()));
    if (!count || count >= name.size())
        return {};
    name.resize(count);
    auto directory = std::filesystem::path(name).parent_path();
    if (directory.filename() == L".vise-hot")
        directory = directory.parent_path();
    return directory / L"Veyron.ini";
}

bool focused() noexcept
{
    DWORD process = 0;
    const HWND window = GetForegroundWindow();
    return window && GetWindowThreadProcessId(window, &process) &&
           process == GetCurrentProcessId() && !IsIconic(window);
}

std::uint64_t now_ms() noexcept
{
    return GetTickCount64();
}

}
