#include "heat.hpp"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <new>

namespace veyron {

namespace {

struct alignas(16) PoliceRecord {
    std::uint64_t header;
    std::byte description[0xb8];
    std::uint32_t capacity, used;
    std::uint64_t descriptor;
    LONG64 tier_and_marker;
    std::byte reserved[8];
};

static_assert(offsetof(PoliceRecord, tier_and_marker) == 0xd0);
static_assert(sizeof(PoliceRecord) == 0xe0);
constexpr std::uint32_t heat_marker = 0x6B1418B5;

bool valid(const volatile PoliceRecord& record, std::uint64_t pair) noexcept
{
    const auto header = record.header;
    const auto copies = header >> 32;
    if (pair >> 32 != heat_marker || static_cast<std::uint32_t>(header) != 1 || !copies || copies > 32 ||
        !record.used || record.used > record.capacity || record.capacity > 64)
        return false;
    switch (static_cast<std::uint32_t>(pair)) {
    case 0xDCE6E966:
    case 0xB846A9F9:
    case 0x79899614:
    case 0x622EEB4E:
    case 0x5D81EFFB:
    case 0x9326A70C:
        return true;
    default:
        return false;
    }
}

bool writable(const MEMORY_BASIC_INFORMATION& region) noexcept
{
    return region.State == MEM_COMMIT && region.Type == MEM_PRIVATE && region.Protect == PAGE_READWRITE;
}

bool clear_record(std::uintptr_t address, std::uint64_t header, std::uint64_t descriptor, std::uint64_t tier) noexcept
{
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(reinterpret_cast<void*>(address), &region, sizeof(region)) || !writable(region) ||
        address + sizeof(PoliceRecord) > reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize)
        return false;

    __try {
        auto& record = *reinterpret_cast<volatile PoliceRecord*>(address);
        if (!valid(record, tier) || record.header != header || record.descriptor != descriptor)
            return false;
        const auto cleared = static_cast<LONG64>(heat_marker) << 32;
        const auto expected = static_cast<LONG64>(tier);
        return InterlockedCompareExchange64(&record.tier_and_marker, cleared, expected) == expected;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}

void HeatRecords::inspect(std::uintptr_t begin, std::uintptr_t end) noexcept
{
    __try {
        for (auto address = begin; address + sizeof(PoliceRecord) <= end; address += 16) {
            const auto& record = *reinterpret_cast<const volatile PoliceRecord*>(address);
            const auto pair = static_cast<std::uint64_t>(record.tier_and_marker);
            if (pair >> 32 != heat_marker || !valid(record, pair))
                continue;
            if (count == matches.size()) {
                overflow = true;
                return;
            }
            matches[count++] = {address, record.header, record.descriptor, pair};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
}

int HeatRecords::clear() noexcept
{
    if (overflow)
        return -1;
    int changed = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& match = matches[i];
        if (clear_record(match.address, match.header, match.descriptor, match.tier))
            ++changed;
    }
    return changed == static_cast<int>(count) ? changed : -1;
}

struct HeatSearch::Worker {
    HeatRecords records;
    std::uintptr_t cursor = 0x10000;
    std::uintptr_t region_end = 0;
    bool failed = false;
    std::atomic<bool> cancelled = false;
    std::atomic<bool> finished = true;
    std::atomic<unsigned> percent = 0;
    PTP_WORK work = CreateThreadpoolWork(run, this, nullptr);

    ~Worker()
    {
        if (work) {
            cancelled = true;
            WaitForThreadpoolWorkCallbacks(work, TRUE);
            CloseThreadpoolWork(work);
        }
    }

    static void CALLBACK run(PTP_CALLBACK_INSTANCE, void* context, PTP_WORK) noexcept
    {
        auto& job = *static_cast<Worker*>(context);
        while (!job.cancelled && !job.advance())
            SwitchToThread();
        job.finished.store(true, std::memory_order_release);
    }

    bool advance() noexcept;
};

HeatSearch::HeatSearch() noexcept = default;
HeatSearch::~HeatSearch() = default;
HeatSearch::HeatSearch(HeatSearch&&) noexcept = default;
HeatSearch& HeatSearch::operator=(HeatSearch&&) noexcept = default;

bool HeatSearch::start() noexcept
{
    if (!worker)
        worker.reset(new (std::nothrow) Worker);
    if (!worker || !worker->work || active || !worker->finished.load(std::memory_order_acquire))
        return false;

    worker->records = {};
    worker->failed = false;
    worker->cursor = 0x10000;
    worker->region_end = 0;
    worker->percent = 0;
    worker->cancelled = false;
    worker->finished = false;
    active = true;
    SubmitThreadpoolWork(worker->work);
    return true;
}

void HeatSearch::cancel() noexcept
{
    if (active)
        worker->cancelled = true;
    active = false;
}

bool HeatSearch::ready() const noexcept
{
    return active && !busy();
}

bool HeatSearch::busy() const noexcept
{
    return worker && !worker->finished.load(std::memory_order_acquire);
}

unsigned HeatSearch::progress() const noexcept
{
    return active ? worker->percent.load(std::memory_order_relaxed) : 0;
}

int HeatSearch::clear() noexcept
{
    if (!ready() || worker->failed)
        return -1;
    return worker->records.clear();
}

bool HeatSearch::Worker::advance() noexcept
{
    using namespace std::chrono;
    constexpr std::uintptr_t limit = 0x200000000;
    constexpr std::size_t page = 4096;
    constexpr std::size_t chunk = 256 * 1024;
    const auto deadline = steady_clock::now() + microseconds(750);
    for (int slice = 0; slice < 64 && cursor < limit; ++slice) {
        if (cursor >= region_end) {
            MEMORY_BASIC_INFORMATION region{};
            if (!VirtualQuery(reinterpret_cast<void*>(cursor), &region, sizeof(region))) {
                failed = true;
                return true;
            }
            region_end = std::min(limit, reinterpret_cast<std::uintptr_t>(region.BaseAddress) + region.RegionSize);
            if (region_end <= cursor) {
                failed = true;
                return true;
            }
            if (!writable(region))
                cursor = region_end;
        }
        if (cursor < region_end) {
            const auto stop = std::min(region_end, cursor + chunk);
            PSAPI_WORKING_SET_EX_INFORMATION pages[chunk / page + 1]{};
            const auto size = (stop - cursor) / page + (stop < region_end);
            for (std::size_t i = 0; i < size; ++i)
                pages[i].VirtualAddress = reinterpret_cast<void*>(cursor + i * page);
            if (!QueryWorkingSetEx(GetCurrentProcess(), pages, static_cast<DWORD>(size * sizeof(*pages)))) {
                failed = true;
                return true;
            }
            auto start = cursor;
            for (std::size_t i = 0; i < size; ++i) {
                if (!pages[i].VirtualAttributes.Valid || pages[i].VirtualAttributes.Win32Protection != PAGE_READWRITE) {
                    const auto boundary = cursor + i * page;
                    if (start < boundary)
                        records.inspect(start, boundary);
                    start = boundary + page;
                }
            }
            const auto overlap = stop < region_end ? sizeof(PoliceRecord) - 16 : 0;
            if (start < stop)
                records.inspect(start, stop + overlap);
            cursor = stop;
        }
        if (cancelled || steady_clock::now() >= deadline)
            break;
    }
    percent.store(static_cast<unsigned>(cursor * 100 / limit), std::memory_order_relaxed);
    return cursor >= limit;
}

}
