#pragma once

// Standalone port of VISE's VISE::_CREATE_VEHICLE native (VISE core:
// vehicle_create.hpp / vehicle_create.cpp). The real VISE host registers this
// native; our standalone self-host has no VISE runtime, so the spawner's
// resolve fails and Spawn reports "unavailable in this build". This header
// carries the pure pieces of the port: the game's create-queue request layout,
// the result mapping, and the profile scan pattern that finds the game's
// submit function. The self-host (src/vise/selfhost.cpp) wires them into
// ResolveNativeName / InvokeNative.
//
// Contract kept from the spawner (src/gameplay/vehicle/spawn/spawner.cpp):
// args are 4 cells [model u64][pos xy packed u64][pos z cell u64][heading u64]
// and the native returns i32: 1 the game took the request, 0 its queue is busy
// (retry later), -1 it refused. The vehicle appears on a later tick and the
// caller finds it by model near the position.

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace fast::vise {

inline constexpr uint64_t kVehicleCreateHash = 0x5649534543525631ULL; // "VISECRV1"
inline constexpr const char kVehicleCreateName[] = "VISE::_CREATE_VEHICLE";
inline constexpr uint32_t kVehicleCreateArgCount = 4u;

// What the game's submit writes to its status (seen in game 1.0.2.1).
inline constexpr int32_t kVehicleCreateStatusTaken = 5;
inline constexpr int32_t kVehicleCreateStatusBusy = 1;
inline constexpr uint32_t kVehicleCreateNoRequest = 0xFFFFFFFFu;
// Submit reads a table of 12 callback pointers; all zero means none.
inline constexpr std::size_t kVehicleCreateCallbackBytes = 12u * sizeof(void*);

struct alignas(16) VehicleCreatePosition {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float pad = 0.0f;
};
static_assert(sizeof(VehicleCreatePosition) == 16);

// The request the game's create queue takes (0xC0 bytes in game 1.0.2.1).
// FillVehicleCreateRequest sets only the fields marked in VISE's original; the
// rest stay zero, as the game's own requests for a plain vehicle have them.
struct alignas(16) VehicleCreateRequest {
    uint64_t model = 0u;              // +0x00 64-bit model hash
    uint32_t random_type = 0u;        // +0x08 0: the model given
    uint32_t reserved0 = 0u;          // +0x0C
    void* variation = nullptr;        // +0x10 none
    uint32_t variation_hash = 0u;     // +0x18
    int32_t region = 0;               // +0x1C -1: the default
    VehicleCreatePosition position{}; // +0x20
    float heading = 0.0f;             // +0x30 radians
    float ground_offset = 0.0f;       // +0x34
    uint8_t flags[0x18]{};            // +0x38 two set: +0x3A and +0x45
    float tuning = 0.0f;              // +0x50
    float placement_radius = 0.0f;    // +0x54 3 m
    uint64_t reserved1 = 0u;          // +0x58
    uint32_t mod_capacity = 0u;       // +0x60 9: room in inline_mods
    uint32_t mod_count = 0u;          // +0x64 none
    uint32_t* mods = nullptr;         // +0x68 inline_mods
    uint32_t inline_mods[9]{};        // +0x70
    uint32_t reserved2[3]{};          // +0x94
    VehicleCreatePosition rotation{}; // +0xA0
    uint32_t script_hash = 0u;        // +0xB0
    int32_t source_index = 0;         // +0xB4 -1: none
    float extra_tuning = 0.0f;        // +0xB8
    uint32_t reserved3 = 0u;          // +0xBC
};
static_assert(sizeof(VehicleCreateRequest) == 0xC0);
static_assert(offsetof(VehicleCreateRequest, position) == 0x20);
static_assert(offsetof(VehicleCreateRequest, heading) == 0x30);
static_assert(offsetof(VehicleCreateRequest, flags) == 0x38);
static_assert(offsetof(VehicleCreateRequest, placement_radius) == 0x54);
static_assert(offsetof(VehicleCreateRequest, mod_capacity) == 0x60);
static_assert(offsetof(VehicleCreateRequest, mods) == 0x68);
static_assert(offsetof(VehicleCreateRequest, inline_mods) == 0x70);
static_assert(offsetof(VehicleCreateRequest, rotation) == 0xA0);
static_assert(offsetof(VehicleCreateRequest, source_index) == 0xB4);

// The request for a plain vehicle of `model`, as the game's own create
// requests have it (port of VISE's fill_request).
inline void FillVehicleCreateRequest(VehicleCreateRequest& r, uint64_t model, float x, float y,
                                    float z, float heading) noexcept
{
    r.model = model;
    r.region = -1;
    r.position = VehicleCreatePosition{x, y, z, 0.0f};
    r.heading = heading;
    r.flags[0x3Au - 0x38u] = 1u;
    r.flags[0x45u - 0x38u] = 1u;
    r.placement_radius = 3.0f;
    r.mod_capacity = 9u;
    r.mods = r.inline_mods;
    r.source_index = -1;
}

// Maps the game's submit result to the native's i32 contract (port of the tail
// of VISE's vehicle_create_native): 1 taken, 0 busy, -1 refused.
inline int32_t MapVehicleCreateResult(uint32_t id, int32_t status) noexcept
{
    if (status == kVehicleCreateStatusTaken && id != kVehicleCreateNoRequest)
        return 1;
    if (status == kVehicleCreateStatusBusy && id == kVehicleCreateNoRequest)
        return 0;
    return -1;
}

// The VISE profile's hooks.vehicle_create "submit" scan pattern for build
// 1.0.2.1: finds the game's vehicle create queue submit function. 169 bytes,
// 24 wildcard bytes (six rel32 call targets).
inline constexpr std::size_t kVehicleCreatePatternSize = 169;
inline constexpr uint8_t kVehicleCreatePattern[] = {
0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x68, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x29, 0xBC,
0x24, 0x50, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x29, 0xB4, 0x24, 0x40, 0x08, 0x00, 0x00, 0xC5, 0x78,
0x29, 0xAC, 0x24, 0x30, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x29, 0xA4, 0x24, 0x20, 0x08, 0x00, 0x00,
0xC5, 0x78, 0x29, 0x9C, 0x24, 0x10, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x29, 0x94, 0x24, 0x00, 0x08,
0x00, 0x00, 0xC5, 0x78, 0x29, 0x8C, 0x24, 0xF0, 0x07, 0x00, 0x00, 0xC5, 0x78, 0x29, 0x84, 0x24,
0xE0, 0x07, 0x00, 0x00, 0xC5, 0xF8, 0x29, 0xBC, 0x24, 0xD0, 0x07, 0x00, 0x00, 0xC5, 0xF8, 0x29,
0xB4, 0x24, 0xC0, 0x07, 0x00, 0x00, 0x48, 0x89, 0xCB, 0x31, 0xC9, 0x4C, 0x89, 0xC6, 0x48, 0x89,
0xD7, 0x41, 0xC7, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x0F,
0x84, 0x00, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD9, 0x31, 0xD2, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x84,
0xC0, 0x0F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x48, 0x89, 0xD9, 0x31, 0xD2, 0xE8, 0x00, 0x00, 0x00,
0x00, 0x84, 0xC0, 0x0F, 0x84, 0x00, 0x00, 0x00, 0x00
};
inline constexpr bool kVehicleCreatePatternWild[] = {
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0,
0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0,
0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1,
1, 0, 0, 0, 0, 1, 1, 1, 1
};
static_assert(sizeof(kVehicleCreatePattern) == kVehicleCreatePatternSize);
static_assert(sizeof(kVehicleCreatePatternWild) == kVehicleCreatePatternSize);

// True when the 169 pattern bytes match at `data` (wildcards match anything).
// The caller guarantees 169 readable bytes at `data`.
inline bool MatchVehicleCreateAt(const uint8_t* data) noexcept
{
    for (std::size_t i = 0; i < kVehicleCreatePatternSize; ++i) {
        if (kVehicleCreatePatternWild[i])
            continue;
        if (data[i] != kVehicleCreatePattern[i])
            return false;
    }
    return true;
}

// Scans the title image's executable RVA ranges for the submit pattern and
// returns the first match's RVA, or 0. Memory is read at image_base + rva;
// ranges are (first_rva, last_rva) pairs exactly as the self-host keeps them.
inline uint64_t FindVehicleCreateSubmit(const std::vector<std::pair<uint64_t, uint64_t>>& ranges,
                                        uint64_t image_base, uint64_t image_size) noexcept
{
    if (image_base == 0u || image_size <= kVehicleCreatePatternSize)
        return 0u;
    for (const auto& range : ranges) {
        if (range.second <= range.first || range.second - range.first < kVehicleCreatePatternSize)
            continue;
        const uint64_t last = range.second - kVehicleCreatePatternSize;
        for (uint64_t rva = range.first; rva <= last; ++rva) {
            const uint8_t* data =
                reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(image_base + rva));
            if (MatchVehicleCreateAt(data))
                return rva;
        }
    }
    return 0u;
}

} // namespace fast::vise