#include "gameplay/tools.hpp"
#include "world.hpp"

#include <windows.h>

#include <algorithm>
#include <chrono>

namespace {

using namespace veyron;

void check(bool valid, const char* message)
{
    if (!valid) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

constexpr unsigned tier = 0x79899614;
constexpr unsigned marker = 0x6B1418B5;

void populate(unsigned* words)
{
    words[0] = 1;
    words[1] = 2;
    words[0xc0 / 4] = 6;
    words[0xc4 / 4] = 5;
    words[0xd0 / 4] = tier;
    words[0xd4 / 4] = marker;
}

void validation(unsigned* words)
{
    const auto start = reinterpret_cast<std::uintptr_t>(words);
    for (unsigned index : {0u, 1u, 0xc0u / 4, 0xc4u / 4, 0xd0u / 4, 0xd4u / 4}) {
        populate(words);
        words[index] = 0;
        HeatRecords invalid;
        invalid.inspect(start, start + 0xe0);
        check(invalid.clear() == 0, "Invalid record accepted");
    }

    populate(words);
    HeatRecords stale;
    stale.inspect(start, start + 0xe0);
    words[0xd0 / 4] = 0x622EEB4E;
    check(stale.clear() == -1 && words[0xd0 / 4] == 0x622EEB4E, "Changed tier overwritten");

    populate(words);
    HeatRecords reused;
    reused.inspect(start, start + 0xe0);
    words[1] = 1;
    check(reused.clear() == -1 && words[0xd0 / 4] == tier, "Changed header overwritten");

    populate(words);
    HeatRecords protected_page;
    protected_page.inspect(start, start + 0xe0);
    DWORD previous{};
    check(VirtualProtect(words, 4096, PAGE_READONLY, &previous), "Cannot protect fixture");
    check(protected_page.clear() == -1 && words[0xd0 / 4] == tier, "Read-only page changed");
    check(VirtualProtect(words, 4096, PAGE_READWRITE, &previous), "Cannot restore fixture");

    for (int i = 0; i < 33; ++i)
        populate(words + i * 64);
    HeatRecords overflow;
    overflow.inspect(start, start + 33 * 256);
    check(overflow.clear() == -1 && words[0xd0 / 4] == tier, "Overflow must abort the clear");
    std::fill_n(words, 33 * 64, 0u);
}

}

int main()
{
    using namespace std::chrono;
    constexpr unsigned size = 32 * 1024 * 1024;
    unsigned* data = nullptr;
    for (std::uintptr_t base = 0x100000000; !data && base < 0x200000000; base += size)
        data = static_cast<unsigned*>(VirtualAlloc(reinterpret_cast<void*>(base), size,
                                                   MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    check(data != nullptr, "Could not reserve a low-address fixture");
    validation(data);
    std::fill_n(data, size / sizeof(unsigned), 0u);

    test::World world;
    vise_host_api_v1 api{};
    api.size = sizeof(api);
    api.abi_major = VISE_ABI_MAJOR;
    api.abi_minor = VISE_ABI_MINOR;
    api.ctx = &world;
    api.query_capability = [](void*, vise_str_view_t name, int32_t* present) {
        *present = vise::view(name) == "natives";
        return VISE_OK;
    };
    api.invoke_native = [](void* ctx, uint64_t hash, vise_native_ctx_v1* call) {
        return static_cast<test::World*>(ctx)->invoke(hash, *call);
    };
    api.target_image = [](void*, vise_target_image_info_v1* target) {
        target->build = vise::view("1.0.2.1");
        target->image_size = 184995840;
        target->coff_timestamp = 0x6AF783D4;
        return VISE_OK;
    };
    const vise::Host host(&api);
    Gameplay gameplay;
    auto* crossing = data + (256 * 1024 - 16) / 4;
    auto* end_record = data + (size - 0xe0) / 4;
    for (int stars : {0, 3}) {
        world.wanted = stars;
        populate(crossing);
        populate(end_record);
        check(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking, "Clear did not start");
        check(gameplay.update(host, 500) == ToolResult::checking, "Unexpected profile mismatch");
        check(gameplay.pending(), "Heat check was not scheduled");
        gameplay.cancel(host);
        check(!gameplay.pending() && crossing[52] == tier && end_record[52] == tier, "Cancellation wrote data");
        world.wanted = stars;
        check(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking, "Retry did not start");
        int ticks = 0;
        long long peak = 0;
        ToolResult result{};
        while (gameplay.pending() && ticks < 1000) {
            const auto before = steady_clock::now();
            result = gameplay.update(host, 500 + ticks * 16);
            peak = std::max(peak, duration_cast<microseconds>(steady_clock::now() - before).count());
            ++ticks;
            if (gameplay.pending())
                Sleep(5);
        }
        check(result == ToolResult::cleared && !world.wanted, "Heat clearance failed");
        check(!crossing[52] && !end_record[52] && crossing[53] == marker && end_record[53] == marker, "Tier or marker mismatch");
        std::printf("32 MiB fixture, %d initial stars, %d ticks, slowest script tick %lld us\n", stars, ticks, peak);
    }
    check(world.clears == 2, "Unexpected extra wanted calls");
    populate(crossing);
    check(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking, "Timeout request failed");
    check(gameplay.update(host, 1) == ToolResult::checking, "Zero stars should start a search immediately");
    check(gameplay.update(host, 4000) == ToolResult::timed_out && !gameplay.pending(), "Timeout not enforced");
    check(gameplay.update(host, 4100) == ToolResult::none && crossing[52] == tier, "Late result applied");
    check(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking, "Expected a heat-only request");
    check(gameplay.update(host, 500) == ToolResult::checking, "Search did not start");
    world.mission = true;
    ToolResult result = ToolResult::checking;
    for (int tick = 0; gameplay.pending() && tick < 1000; ++tick) {
        Sleep(5);
        result = gameplay.update(host, 510 + tick * 10);
    }
    check(result == ToolResult::in_mission && crossing[52] == tier, "Mission change must block writes");
    check(VirtualFree(data, 0, MEM_RELEASE), "Cannot free fixture");
}
