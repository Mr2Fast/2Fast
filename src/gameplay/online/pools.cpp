#include "pools.hpp"

#include <windows.h>

#include <tlhelp32.h>

#include <atomic>
#include <cstring>
#include <vector>

namespace fast::online::pools {

namespace {

// Code signatures and pool offsets of the GTA VI 1.0.2.1 title, taken from
// FasterMP's own pool walker (sixm's pool.rs). They belong to one build: every
// read below is validated by signature before the pool is trusted, and the
// layout is checked field by field, so a mismatch degrades to "no puppets".
constexpr std::uintptr_t kLock = 0x4B40;           // void lock(std::uintptr_t data)
constexpr std::uintptr_t kUnlock = 0x4D9DAB0;      // void unlock(std::uintptr_t data)
constexpr std::uintptr_t kGuidOf = 0x1FBAC0;       // void guid_of(item, u64 out[2], u32 count)
constexpr std::uintptr_t kNativeLock = 0xAAD44E0;  // data argument passed to lock/unlock
constexpr std::uintptr_t kPools = 0xABBE7C0;       // pool pointer array; [3] is peds
constexpr unsigned kPeds = 3;
constexpr unsigned kMost = 4096;

const unsigned char kLockSig[8] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53};
const unsigned char kUnlockSig[8] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A};
const unsigned char kGuidOfSig[8] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xC5};

// Reads `len` bytes of this process at `at`. ReadProcessMemory with a null
// handle reads the current process, which is what a plugin DLL inside the game
// wants. The guard mirrors the reference walker's: nothing lives below 0x10000.
bool copy(std::uintptr_t at, void* to, std::size_t len) noexcept
{
    SIZE_T got = 0;
    return at > 0x10000 && ReadProcessMemory(nullptr, reinterpret_cast<LPCVOID>(at), to, len, &got) &&
           got == len;
}

bool holds(std::uintptr_t at, const unsigned char (&sig)[8]) noexcept
{
    unsigned char buf[8] = {};
    return copy(at, buf, sizeof(buf)) && std::memcmp(buf, sig, sizeof(buf)) == 0;
}

bool is_title(std::uintptr_t base) noexcept
{
    return holds(base + kLock, kLockSig) && holds(base + kUnlock, kUnlockSig) &&
           holds(base + kGuidOf, kGuidOfSig);
}

// Last resort for a title mapped by hand under an unknown name. Querying every
// region of the process once; the reference walker saw it stall for 30 s once
// on a stood-still game, so it runs at most one time per process.
std::uintptr_t walk_memory() noexcept
{
    MEMORY_BASIC_INFORMATION mbi{};
    std::uintptr_t at = 0x10000;
    std::uintptr_t last = 0;
    while (VirtualQuery(reinterpret_cast<LPCVOID>(at), &mbi, sizeof(mbi))) {
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
        const std::uintptr_t alloc = reinterpret_cast<std::uintptr_t>(mbi.AllocationBase);
        const std::uintptr_t end = base + mbi.RegionSize;
        if (mbi.State != MEM_FREE && alloc != last) {
            last = alloc;
            if (is_title(last))
                return last;
        }
        if (end < base)
            break;  // uintptr_t wrapped; nothing above
        at = end;
    }
    return 0;
}

// The title base, cached after the first success and revalidated cheaply so an
// unload is noticed. Order: the name larp gives it, then every loaded module,
// then the one-shot memory walk.
std::uintptr_t title_base() noexcept
{
    static std::uintptr_t cached = 0;
    if (cached && is_title(cached))
        return cached;
    cached = 0;
    if (HMODULE named = GetModuleHandleW(L"larp-image-b99f876b74d4a77f.dll")) {
        const auto base = reinterpret_cast<std::uintptr_t>(named);
        if (is_title(base))
            return cached = base;
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me{sizeof(me)};
        if (Module32FirstW(snap, &me)) {
            do {
                const auto base = reinterpret_cast<std::uintptr_t>(me.modBaseAddr);
                if (base && is_title(base)) {
                    CloseHandle(snap);
                    return cached = base;
                }
            } while (Module32NextW(snap, &me));
        }
        CloseHandle(snap);
    }
    static std::atomic<bool> looked{false};
    bool expected = false;
    if (looked.compare_exchange_strong(expected, true))
        cached = walk_memory();
    return cached;
}

bool starts_with_sixm(const wchar_t* name) noexcept
{
    static constexpr wchar_t prefix[4] = {'s', 'i', 'x', 'm'};
    for (int i = 0; i < 4; ++i) {
        wchar_t c = name[i];
        if (c >= L'A' && c <= L'Z')
            c += 32;
        if (c != prefix[i])
            return false;
    }
    const wchar_t end = name[4];
    return end == 0 || end == L'.' || end == L'_' || end == L'-';
}

}  // namespace

TestSeams seams;

bool fastermp_loaded() noexcept
{
    if (seams.loaded)
        return seams.loaded();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE)
        return false;
    MODULEENTRY32W me{sizeof(me)};
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (starts_with_sixm(me.szModule)) {
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

bool ped_guids(vise::NativeHandle* out, unsigned capacity, unsigned& found) noexcept
{
    found = 0;
    if (seams.walk)
        return seams.walk(out, capacity, found);

    const std::uintptr_t base = title_base();
    if (!base)
        return false;

    // x64 has one calling convention, so raw function pointers work. The pool
    // is walked under the lock the natives themselves take, and every field is
    // checked before it is trusted.
    using LockFn = void (*)(std::uintptr_t);
    using GuidFn = void (*)(std::uintptr_t, std::uint64_t*, std::uint32_t);
    const auto lock = reinterpret_cast<LockFn>(base + kLock);
    const auto unlock = reinterpret_cast<LockFn>(base + kUnlock);
    const auto guid_of = reinterpret_cast<GuidFn>(base + kGuidOf);

    std::uintptr_t pool = 0;
    if (!copy(base + kPools + kPeds * 8, &pool, sizeof(pool)) || !pool)
        return false;
    std::uintptr_t items = 0, flags = 0;
    std::uint32_t size = 0, mask = 0, capacity_raw = 0;
    if (!copy(pool, &items, sizeof(items)) || !copy(pool + 8, &size, sizeof(size)) ||
        !copy(pool + 12, &capacity_raw, sizeof(capacity_raw)) || !copy(pool + 40, &flags, sizeof(flags)) ||
        !copy(pool + 48, &mask, sizeof(mask)) || !items || !size || !flags || !mask)
        return false;

    const unsigned cap = capacity_raw < kMost ? capacity_raw : kMost;
    static thread_local std::vector<std::uint32_t> flags_buf;
    flags_buf.resize(cap);

    // The lock is released even when the walk faults, so a broken read cannot
    // leave the game holding its own pool lock forever (every later user of
    // the pool would then block and the game would freeze).
    bool ok = false;
    unsigned seen = 0;
    __try {
        lock(base + kNativeLock);
        ok = copy(flags, flags_buf.data(), static_cast<std::size_t>(cap) * sizeof(std::uint32_t));
        if (ok) {
            for (unsigned i = 0; i < cap; ++i) {
                if ((flags_buf[i] & mask) != mask)
                    continue;
                std::uint64_t guid[2] = {0, 0};
                guid_of(items + static_cast<std::uintptr_t>(i) * size, guid, 2);
                if (!guid[0] && !guid[1])
                    continue;
                ++seen;
                if (seen <= capacity)
                    out[seen - 1] = vise::NativeHandle{guid[0], guid[1]};
            }
        }
    } __finally {
        unlock(base + kNativeLock);
    }

    found = seen;
    return ok;
}

}  // namespace fast::online::pools