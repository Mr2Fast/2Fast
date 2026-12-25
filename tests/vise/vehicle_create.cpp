// Tests for the standalone VISE::_CREATE_VEHICLE port: the request fill, the
// result mapping and the submit pattern scan, without the game.
#include "vise/vehicle_create_shim.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

using namespace fast::vise;

int main()
{
    // The request layout is fixed by the game (0xC0 bytes); the header's
    // static_asserts pin the field offsets. Fill checks.
    VehicleCreateRequest r{};
    FillVehicleCreateRequest(r, 0xAABBCCDDEEFF0011ULL, 1.5f, -2.5f, 30.0f, 1.25f);
    CHECK(r.model == 0xAABBCCDDEEFF0011ULL);
    CHECK(r.region == -1);
    CHECK(r.position.x == 1.5f && r.position.y == -2.5f && r.position.z == 30.0f);
    CHECK(r.position.pad == 0.0f);
    CHECK(r.heading == 1.25f);
    CHECK(r.flags[0x3Au - 0x38u] == 1u && r.flags[0x45u - 0x38u] == 1u);
    for (std::size_t i = 0; i < sizeof(r.flags); ++i)
        if (i != 0x3Au - 0x38u && i != 0x45u - 0x38u)
            CHECK(r.flags[i] == 0u);
    CHECK(r.placement_radius == 3.0f);
    CHECK(r.mod_capacity == 9u && r.mod_count == 0u && r.mods == r.inline_mods);
    CHECK(r.source_index == -1);
    CHECK(r.random_type == 0u && r.variation == nullptr);
    CHECK(r.ground_offset == 0.0f && r.tuning == 0.0f && r.extra_tuning == 0.0f);
    CHECK(r.script_hash == 0u);
    for (int i = 0; i < 9; ++i)
        CHECK(r.inline_mods[i] == 0u);
    CHECK(r.rotation.x == 0.0f && r.rotation.y == 0.0f && r.rotation.z == 0.0f);

    // Result mapping: taken -> 1, busy -> 0, anything else -> -1.
    CHECK(MapVehicleCreateResult(0x1234u, kVehicleCreateStatusTaken) == 1);
    CHECK(MapVehicleCreateResult(kVehicleCreateNoRequest, kVehicleCreateStatusBusy) == 0);
    CHECK(MapVehicleCreateResult(kVehicleCreateNoRequest, kVehicleCreateStatusTaken) == -1);
    CHECK(MapVehicleCreateResult(0x1234u, kVehicleCreateStatusBusy) == -1);
    CHECK(MapVehicleCreateResult(0u, 0) == -1);
    CHECK(MapVehicleCreateResult(0u, 99) == -1);

    // Scan: a fake title image with the pattern embedded at a known rva. The
    // wildcard bytes are written as 0x42, proving them free.
    std::vector<uint8_t> image(4096u, 0x90u);
    const std::size_t where = 1234u;
    for (std::size_t i = 0; i < kVehicleCreatePatternSize; ++i)
        image[where + i] = kVehicleCreatePatternWild[i] ? static_cast<uint8_t>(0x42u)
                                                        : kVehicleCreatePattern[i];
    const uint64_t base = reinterpret_cast<uint64_t>(image.data());
    std::vector<std::pair<uint64_t, uint64_t>> ranges{{0u, image.size()}};
    CHECK(FindVehicleCreateSubmit(ranges, base, image.size()) == where);

    // No ranges: nothing to scan.
    CHECK(FindVehicleCreateSubmit({}, base, image.size()) == 0u);

    // One broken non-wildcard byte kills the only match.
    image[where + 5u] = static_cast<uint8_t>(image[where + 5u] ^ 0xFFu);
    CHECK(FindVehicleCreateSubmit(ranges, base, image.size()) == 0u);

    // An image no larger than the pattern can never match.
    CHECK(FindVehicleCreateSubmit(ranges, base, kVehicleCreatePatternSize) == 0u);

    std::puts("vehicle create shim tests passed");
    return 0;
}