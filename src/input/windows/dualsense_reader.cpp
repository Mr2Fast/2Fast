#include "dualsense_reader.hpp"

#include <memory>
#include <new>

namespace veyron {

static HANDLE open_dualsense() noexcept
{
    UINT count = 0;
    constexpr UINT size = sizeof(RAWINPUTDEVICELIST);
    if (GetRawInputDeviceList(nullptr, &count, size) != 0 || !count)
        return INVALID_HANDLE_VALUE;
    auto devices = std::unique_ptr<RAWINPUTDEVICELIST[]>(new (std::nothrow) RAWINPUTDEVICELIST[count]);
    if (!devices)
        return INVALID_HANDLE_VALUE;
    const auto found = GetRawInputDeviceList(devices.get(), &count, size);
    if (found == UINT(-1))
        return INVALID_HANDLE_VALUE;

    for (UINT i = 0; i < found; ++i) {
        if (devices[i].dwType != RIM_TYPEHID)
            continue;
        const auto handle = devices[i].hDevice;
        RID_DEVICE_INFO info{};
        UINT bytes = info.cbSize = sizeof(info);
        if (GetRawInputDeviceInfoW(handle, RIDI_DEVICEINFO, &info, &bytes) == UINT(-1))
            continue;

        const auto& hid = info.hid;
        if (hid.usUsagePage != 1 || hid.usUsage != 5 || hid.dwVendorId != 0x054C ||
            (hid.dwProductId != 0x0CE6 && hid.dwProductId != 0x0DF2))
            continue;

        wchar_t path[1024]{};
        UINT length = static_cast<UINT>(std::size(path));
        if (GetRawInputDeviceInfoW(handle, RIDI_DEVICENAME, path, &length) == UINT(-1))
            continue;
        HANDLE device = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (device != INVALID_HANDLE_VALUE)
            return device;
    }
    return INVALID_HANDLE_VALUE;
}

void DualSenseReader::close() noexcept
{
    if (pending) {
        CancelIoEx(device, &request);
        DWORD bytes = 0;
        GetOverlappedResult(device, &request, &bytes, TRUE);
        pending = false;
    }
    if (device != INVALID_HANDLE_VALUE) {
        CloseHandle(device);
        device = INVALID_HANDLE_VALUE;
    }
    latest = {};
    retry_at = 0;
}

Gamepad DualSenseReader::poll(std::uint64_t now) noexcept
{
    if (device == INVALID_HANDLE_VALUE) {
        if (now < retry_at)
            return {};
        device = open_dualsense();
        if (device == INVALID_HANDLE_VALUE) {
            retry_at = now + 1000;
            return {};
        }
        last_report = now;
    }

    constexpr int max_reports_per_tick = 64;
    for (int i = 0; i < max_reports_per_tick; ++i) {
        DWORD bytes = 0;
        if (!pending) {
            request = {};
            if (!ReadFile(device, report.data(), static_cast<DWORD>(report.size()), &bytes, &request)) {
                if (GetLastError() != ERROR_IO_PENDING)
                    break;
                pending = true;
            }
        }
        if (pending) {
            if (!GetOverlappedResult(device, &request, &bytes, FALSE)) {
                if (GetLastError() == ERROR_IO_INCOMPLETE && now - last_report < 750)
                    return latest;
                break;
            }
            pending = false;
        }
        if (!bytes)
            break;
        if (auto sample = decode_dualsense({report.data(), bytes}); sample.id) {
            latest = sample;
            last_report = now;
        }
        if (i + 1 == max_reports_per_tick)
            return latest;
    }
    close();
    retry_at = now + 1000;
    return {};
}

}
