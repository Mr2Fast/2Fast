// 2Fast standalone self-host DLL.
//
// Implements our OWN vise_host_api_v1 (there is no VISE host in-process), boots
// the menu through fast::vise::plugin_init, then runs a worker thread that drives
// the tick / hud / key callbacks while rendering a CPU-framebuffer overlay over
// the game window. The menu + gameplay code is reused unchanged; only the host
// contract and the presentation layer are new here.
//
// Included by DllMain (DLL_PROCESS_ATTACH -> install, DLL_PROCESS_DETACH ->
// shutdown). The loader (src/loader/loader.cpp) injects this DLL mid-game with
// CreateRemoteThread(LoadLibraryW).

// renderer.hpp forward-declares the Win32 handle structs as opaque markers, so
// it MUST be included before <windows.h> re-typedefs them.
#include "selfhost.hpp"
#include "renderer.hpp"
#include "plugin.hpp"
#include "natives_table.inc"
#include "vehicle_create_shim.hpp"

#include <vise.h>

#include <windows.h>
#include <tlhelp32.h>
#include <intrin.h>
#include <io.h>
#include <share.h>

#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace fast::selfhost {
namespace {

// ---- GTA VI native handler convention (CptnTrainer ground truth) ----
// Handlers take ONE pointer. args/ret point at the caller's slots, count is the
// argument count, retc is always 4, rest is reserved and zero-filled.
struct GameCallContext {
    uint64_t* args;
    uint64_t* ret;
    int32_t   count;
    int32_t   retc;
    uint32_t  rest[22];
};
using NativeHandler = void (VISE_CALL*)(GameCallContext*);

// ---- Host state ----
struct SelfHost {
    vise_host_api_v1 api{};

    // The title image the runner maps as a module. NOT the process main
    // module (that is the runner's own host exe); native RVAs live in here.
    uint64_t image_base = 0;
    uint64_t image_size = 0;
    uint32_t coff_timestamp = 0;
    // Executable RVA ranges of the title image (InvokeNative's guard).
    std::vector<std::pair<uint64_t, uint64_t>> exec_ranges;

    // Standalone VISE::_CREATE_VEHICLE (see vehicle_create_shim.hpp): the
    // game's create queue submit function, found by pattern scan once the
    // title image is up. The fault latch refuses calls after the game faults
    // inside it, like VISE's on_fault.
    uint64_t create_submit_rva = 0;
    std::atomic<bool> create_disabled{false};

    // Registered callbacks (filled by the menu via register_tick/hud/key).
    vise_tick_fn  tick_fn = nullptr;
    void*         tick_user = nullptr;
    vise_handle_t tick_handle{};
    vise_hud_fn   hud_fn = nullptr;
    void*         hud_user = nullptr;
    vise_handle_t hud_handle{};
    vise_key_fn   key_fn = nullptr;
    void*         key_user = nullptr;
    vise_handle_t key_handle{};

    std::atomic<uint32_t> next_handle{1};

    Renderer renderer;

    std::thread         worker;
    std::atomic<bool>   running{false};
    std::atomic<bool>   quit{false};

    // Keyboard edge tracking (one bool per virtual-key code).
    bool key_down[256] = {};
};

SelfHost g_host;

std::string g_log_path;   // set by install(); empty disables file logging
std::mutex  g_log_mutex;

constexpr std::string_view kBuild(FAST_GAME_BUILD, sizeof(FAST_GAME_BUILD) - 1);

// ---- Logging ----
void LogLine(const char* prefix, vise_str_view_t message)
{
    char line[1200];
    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int n = std::snprintf(line, sizeof(line), "%02u:%02u:%02u.%03u %.*s %.*s\n",
                                static_cast<unsigned>(st.wHour), static_cast<unsigned>(st.wMinute),
                                static_cast<unsigned>(st.wSecond), static_cast<unsigned>(st.wMilliseconds),
                                static_cast<int>(message.len) + 16, prefix,
                                static_cast<int>(message.len), message.data);
    if (n <= 0)
        return;
    OutputDebugStringA(line);
    if (g_log_path.empty())
        return;
    const std::lock_guard<std::mutex> lock(g_log_mutex);
    // _SH_DENYNO: the CRT default fopen share mode clashes with the loader's
    // read handle while it tails this file, and every line silently vanishes.
    // Read+write sharing keeps the log flowing no matter who is watching.
    std::FILE* f = _fsopen(g_log_path.c_str(), "ab", _SH_DENYNO);
    if (f != nullptr) {
        std::fwrite(line, 1, static_cast<size_t>(n), f);
        std::fclose(f);
    }
}

void VISE_CALL HostLog(void* ctx, vise_log_level_t level, vise_str_view_t message)
{
    (void)ctx;
    const char* prefix = "[2Fast:INFO ] ";
    switch (level) {
    case VISE_LOG_TRACE: prefix = "[2Fast:TRACE] "; break;
    case VISE_LOG_DEBUG: prefix = "[2Fast:DEBUG] "; break;
    case VISE_LOG_INFO:  prefix = "[2Fast:INFO ] "; break;
    case VISE_LOG_WARN:  prefix = "[2Fast:WARN ] "; break;
    case VISE_LOG_ERROR: prefix = "[2Fast:ERROR] "; break;
    }
    LogLine(prefix, message);
}

// ---- Crash visibility ----
// The game has died without a trace: no WER event, no dump, no shutdown
// lines. Log every unhandled fault (code, address, owning module, thread, the
// read/write direction, and a backtrace) so the next crash names itself in
// 2fast_selfhost.log instead of vanishing.
// Deliberately does NOT take g_log_mutex — the fault may happen on the
// thread that already holds it.
extern "C" unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);

// SEH wrapper around the backtrace capture: a corrupted stack can fault inside
// it, and this function holds no objects needing unwinding so __try is legal here.
unsigned short SafeBackTrace(void** frames, unsigned long max)
{
    __try {
        return RtlCaptureStackBackTrace(0, max, frames, nullptr);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

void LogException(const char* tag, EXCEPTION_POINTERS* info)
{
    const auto* record = info->ExceptionRecord;
    HMODULE module = nullptr;
    char module_name[MAX_PATH] = "?";
    if (record->ExceptionAddress != nullptr &&
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                          GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(record->ExceptionAddress), &module) &&
        module != nullptr)
        GetModuleFileNameA(module, module_name, static_cast<DWORD>(sizeof(module_name)));

    char access_desc[80] = "";
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2) {
        const long long what = record->ExceptionInformation[0];
        const char* kind = what == 1 ? "write" : (what == 8 ? "execute" : "read");
        std::snprintf(access_desc, sizeof(access_desc), ", %s at %p", kind,
                      reinterpret_cast<void*>(record->ExceptionInformation[1]));
    }

    char msg[448];
    const int n = std::snprintf(msg, sizeof(msg), "%s: 0x%08X at %p (%s), thread %llu%s", tag,
                                record->ExceptionCode, record->ExceptionAddress, module_name,
                                static_cast<unsigned long long>(GetCurrentThreadId()), access_desc);

    std::string text;
    if (n > 0)
        text.assign(msg, static_cast<size_t>(n));
    OutputDebugStringA(text.c_str());
    OutputDebugStringA("\n");

    // Backtrace: name the call chain that reached the fault so an engine null
    // write can be tied to a native or subsystem without symbols.
    void* frames[20] = {};
    const unsigned short got = SafeBackTrace(frames, 20);
    std::string bt;
    for (unsigned short i = 0; i < got; ++i) {
        HMODULE m2 = nullptr;
        char nm2[MAX_PATH] = "?";
        if (frames[i] != nullptr &&
            GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                              reinterpret_cast<LPCSTR>(frames[i]), &m2) &&
            m2 != nullptr) {
            GetModuleFileNameA(m2, nm2, static_cast<DWORD>(sizeof(nm2)));
            const char* base = nm2;
            for (const char* p = nm2; *p != '\0'; ++p)
                if (*p == '\\') base = p + 1;
            const auto* base_ptr = reinterpret_cast<unsigned char*>(m2);
            const auto* frame_ptr = reinterpret_cast<unsigned char*>(frames[i]);
            char line[176];
            const int ln = std::snprintf(line, sizeof(line), "\n  #%u %p %s+0x%llX",
                                         static_cast<unsigned>(i), frames[i], base,
                                         static_cast<unsigned long long>(frame_ptr - base_ptr));
            if (ln > 0) bt.append(line, static_cast<size_t>(ln));
        } else {
            char line[80];
            const int ln = std::snprintf(line, sizeof(line), "\n  #%u %p ?",
                                         static_cast<unsigned>(i), frames[i]);
            if (ln > 0) bt.append(line, static_cast<size_t>(ln));
        }
    }

    if (g_log_path.empty())
        return;
    std::FILE* f = _fsopen(g_log_path.c_str(), "ab", _SH_DENYNO);
    if (f != nullptr) {
        std::fprintf(f, "[2Fast:ERROR] %s%s\n", text.c_str(), bt.c_str());
        std::fclose(f);
    }
}

// Catch-all for faults that reach the system's unhandled-exception path before
// Windows Error Reporting takes over. EXCEPTION_CONTINUE_SEARCH hands the
// fault on to the normal WER handling.
LONG WINAPI UnhandledExceptionFilter(EXCEPTION_POINTERS* info)
{
    LogException("unhandled exception", info);
    return EXCEPTION_CONTINUE_SEARCH;
}

// Menu-cycle fault counter: log the first few faults, then stay quiet so a
// broken game native cannot flood the log at frame rate.
std::atomic<uint32_t> g_cycle_faults{0};

int CycleFaultFilter(EXCEPTION_POINTERS* info)
{
    const uint32_t count = g_cycle_faults.fetch_add(1, std::memory_order_relaxed) + 1;
    if (count <= 5 || count % 500 == 0) {
        char tag[32];
        const int n = std::snprintf(tag, sizeof(tag), "menu cycle fault #%u", count);
        LogException(n > 0 ? tag : "menu cycle fault", info);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

// ---- Registration callbacks ----
vise_status_t VISE_CALL RegisterTick(void* ctx, vise_tick_fn fn, void* user, vise_handle_t* out)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    self.tick_fn = fn;
    self.tick_user = user;
    self.tick_handle = vise_handle_t{self.next_handle.fetch_add(1), 1};
    if (out) *out = self.tick_handle;
    return VISE_OK;
}

vise_status_t VISE_CALL UnregisterTick(void* ctx, vise_handle_t handle)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (handle.id == self.tick_handle.id) {
        self.tick_fn = nullptr;
        self.tick_handle = vise_handle_t{};
    }
    return VISE_OK;
}

vise_status_t VISE_CALL RegisterHud(void* ctx, vise_hud_fn fn, void* user, vise_handle_t* out)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    self.hud_fn = fn;
    self.hud_user = user;
    self.hud_handle = vise_handle_t{self.next_handle.fetch_add(1), 1};
    if (out) *out = self.hud_handle;
    return VISE_OK;
}

vise_status_t VISE_CALL UnregisterHud(void* ctx, vise_handle_t handle)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (handle.id == self.hud_handle.id) {
        self.hud_fn = nullptr;
        self.hud_handle = vise_handle_t{};
    }
    return VISE_OK;
}

vise_status_t VISE_CALL RegisterKey(void* ctx, vise_key_fn fn, void* user, vise_handle_t* out)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    self.key_fn = fn;
    self.key_user = user;
    self.key_handle = vise_handle_t{self.next_handle.fetch_add(1), 1};
    if (out) *out = self.key_handle;
    return VISE_OK;
}

vise_status_t VISE_CALL UnregisterKey(void* ctx, vise_handle_t handle)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (handle.id == self.key_handle.id) {
        self.key_fn = nullptr;
        self.key_handle = vise_handle_t{};
    }
    return VISE_OK;
}

// ---- Capability / identity ----
vise_status_t VISE_CALL QueryCapability(void* ctx, vise_str_view_t name, int32_t* out_present)
{
    (void)ctx;
    if (!out_present) return VISE_ERR_INVALID_ARG;
    const std::string_view n(name.data, name.len);
    const bool present =
        n == "script_tick" || n == "target_image" || n == "overlay_draw" ||
        n == "keyboard" || n == "natives" || n == "natives_by_name" || n == "events";
    *out_present = present ? 1 : 0;
    return VISE_OK;
}

vise_status_t VISE_CALL TargetImage(void* ctx, vise_target_image_info_v1* out)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (!out) return VISE_ERR_INVALID_ARG;
    if (out->size == 0u) out->size = sizeof(*out);
    if (self.image_base == 0u) return VISE_ERR_UNAVAILABLE;
    out->coff_timestamp = self.coff_timestamp;
    out->base_address = self.image_base;
    out->image_size = self.image_size;
    out->build = vise_str_view_t{kBuild.data(), kBuild.size()};
    return VISE_OK;
}

vise_status_t VISE_CALL IsMenuOpen(void* ctx, int32_t* out_open)
{
    (void)ctx;
    if (!out_open) return VISE_ERR_INVALID_ARG;
    // No foreign VISE menu steals input in the standalone host.
    *out_open = 0;
    return VISE_OK;
}

// ---- Native invocation ----
// Stale-table guard: a native is only called when its RVA resolves inside the
// title image AND lands on an executable section. Otherwise log it once and
// report NOT_FOUND instead of jumping into a data page (executing a read-write
// page was the access violation this replaces).
std::mutex g_native_mutex;
std::vector<uint64_t> g_logged_bad_natives;
constexpr std::size_t kMaxBadNativeLogs = 64;

bool InExecutableRva(const SelfHost& self, uint64_t rva) noexcept
{
    for (const auto& range : self.exec_ranges)
        if (rva >= range.first && rva < range.second)
            return true;
    return false;
}

void NoteBadNative(uint64_t hash, uint64_t rva)
{
    std::lock_guard<std::mutex> lock(g_native_mutex);
    for (const uint64_t h : g_logged_bad_natives)
        if (h == hash)
            return;
    if (g_logged_bad_natives.size() >= kMaxBadNativeLogs)
        return;
    g_logged_bad_natives.push_back(hash);
    char msg[224];
    const int n = std::snprintf(msg, sizeof(msg),
                                "native 0x%016llX -> rva 0x%llX (image size 0x%llX): not in an "
                                "executable section, skipped; the natives table may be stale",
                                static_cast<unsigned long long>(hash),
                                static_cast<unsigned long long>(rva),
                                static_cast<unsigned long long>(g_host.image_size));
    if (n > 0)
        LogLine("[2Fast:WARN ] ", { msg, static_cast<size_t>(n) });
}

std::vector<uint64_t> g_logged_faults;

void NoteFaultedNative(uint64_t hash)
{
    std::lock_guard<std::mutex> lock(g_native_mutex);
    for (const uint64_t h : g_logged_faults)
        if (h == hash)
            return;
    if (g_logged_faults.size() >= kMaxBadNativeLogs)
        return;
    g_logged_faults.push_back(hash);
    char msg[160];
    const int n = std::snprintf(msg, sizeof(msg),
                                "native 0x%016llX faulted inside its handler: caught, logged once",
                                static_cast<unsigned long long>(hash));
    if (n > 0)
        LogLine("[2Fast:WARN ] ", { msg, static_cast<size_t>(n) });
}

// Defined with the cycle drive below: true when this thread holds a valid
// title/script TLS context. VISE gates its game function calls the same way.
bool HasScriptCurrent() noexcept;

// ---- VISE::_CREATE_VEHICLE (standalone port) ----
// The real VISE host registers this native; the standalone self-host has no
// VISE runtime, which is why Spawn resolved nothing and reported unavailable.
// The shim reproduces VISE's native on top of the game's own create queue:
// fill a plain-vehicle request, submit with no callbacks, and map the game's
// status to the i32 contract (1 taken, 0 busy, -1 refused). After a fault it
// refuses every call until restart, like VISE's on_fault latch.
vise_status_t InvokeVehicleCreate(SelfHost& self, vise_native_ctx_v1* call)
{
    if (call->arg_count != fast::vise::kVehicleCreateArgCount) {
        call->return_count = 0;
        return VISE_ERR_INVALID_ARG;
    }
    if (self.create_disabled.load(std::memory_order_acquire)) {
        call->return_count = 0;
        return VISE_ERR_UNAVAILABLE;
    }
    if (self.image_base == 0u || self.create_submit_rva == 0u ||
        self.create_submit_rva >= self.image_size ||
        !InExecutableRva(self, self.create_submit_rva)) {
        call->return_count = 0;
        return VISE_ERR_NOT_FOUND;
    }
    // The game's functions need a thread whose TLS carries a valid title
    // context; the worker's degraded cycle has none, and calls there fault.
    if (!HasScriptCurrent()) {
        call->return_count = 0;
        return VISE_ERR_UNAVAILABLE;
    }

    const uint64_t model = call->args[0];
    const uint64_t xy = call->args[1];
    const float x = std::bit_cast<float>(static_cast<uint32_t>(xy));
    const float y = std::bit_cast<float>(static_cast<uint32_t>(xy >> 32u));
    const float z = std::bit_cast<float>(static_cast<uint32_t>(call->args[2]));
    const float heading = std::bit_cast<float>(static_cast<uint32_t>(call->args[3]));
    if (model == 0u || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        !std::isfinite(heading)) {
        call->return_count = 0;
        return VISE_ERR_INVALID_ARG;
    }

    fast::vise::VehicleCreateRequest request{};
    fast::vise::FillVehicleCreateRequest(request, model, x, y, z, heading);
    // No callbacks: the game reads twelve pointers, all null (as VISE passes).
    alignas(16) uint64_t callbacks[fast::vise::kVehicleCreateCallbackBytes / sizeof(uint64_t)] = {};
    auto submit = reinterpret_cast<uint32_t (*)(fast::vise::VehicleCreateRequest*, const void*,
                                                int32_t*)>(
        static_cast<uintptr_t>(self.image_base + self.create_submit_rva));
    int32_t status = 0;
    uint32_t id = fast::vise::kVehicleCreateNoRequest;
    __try {
        status = 0;
        id = submit(&request, callbacks, &status);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        self.create_disabled.store(true, std::memory_order_release);
        char msg[192];
        const int n = std::snprintf(msg, sizeof(msg),
                                    "vehicle create: game submit faulted at rva 0x%llX; Spawn is "
                                    "off until the game restarts",
                                    static_cast<unsigned long long>(self.create_submit_rva));
        if (n > 0)
            LogLine("[2Fast:WARN ] ", { msg, static_cast<size_t>(n) });
        call->return_count = 0;
        return VISE_ERR_INTERNAL;
    }

    if (call->returns)
        call->returns[0] = static_cast<uint64_t>(
            static_cast<int64_t>(fast::vise::MapVehicleCreateResult(id, status)));
    call->return_count = 1;
    return VISE_OK;
}

vise_status_t VISE_CALL InvokeNative(void* ctx, uint64_t native_hash, vise_native_ctx_v1* call)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (!call) return VISE_ERR_INVALID_ARG;
    if (native_hash == fast::vise::kVehicleCreateHash)
        return InvokeVehicleCreate(self, call);
    const uint64_t rva = FindNativeRva(native_hash);
    if (rva == 0u || self.image_base == 0u) {
        call->return_count = 0;
        return VISE_ERR_NOT_FOUND;
    }
    if (rva >= self.image_size || !InExecutableRva(self, rva)) {
        NoteBadNative(native_hash, rva);
        call->return_count = 0;
        return VISE_ERR_NOT_FOUND;
    }
    // 16-byte-aligned slots: handlers may move vectors with aligned loads and
    // stores, so hand them aligned buffers, never the caller's plain arrays.
    alignas(16) uint64_t args_buffer[32] = {};
    alignas(16) uint64_t ret_buffer[32] = {};
    const uint32_t copy_count = call->arg_count < 32u ? call->arg_count : 32u;
    for (uint32_t i = 0; i < copy_count; ++i)
        args_buffer[i] = call->args[i];
    GameCallContext gc{};
    gc.args = args_buffer;
    gc.ret = ret_buffer;
    gc.count = static_cast<int32_t>(copy_count);
    gc.retc = 4;
    auto handler = reinterpret_cast<NativeHandler>(self.image_base + rva);
    // A native that faults (stale entry, or thread state it expects that is
    // missing) is caught here instead of taking the process down.
    __try {
        handler(&gc);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        NoteFaultedNative(native_hash);
        call->return_count = 0;
        return VISE_ERR_INTERNAL;
    }
    if (call->returns) {
        for (uint32_t i = 0; i < 4u; ++i)
            call->returns[i] = ret_buffer[i];
    }
    call->return_count = 4;
    return VISE_OK;
}

vise_status_t VISE_CALL ResolveNativeName(void* ctx, vise_str_view_t name, uint64_t* out_hash)
{
    (void)ctx;
    if (!out_hash) return VISE_ERR_INVALID_ARG;
    const std::string_view n(name.data, name.len);
    if (n == fast::vise::kVehicleCreateName && g_host.create_submit_rva != 0u) {
        // The standalone port stands in for the host's registration, and it
        // resolves only once the submit function has been found.
        *out_hash = fast::vise::kVehicleCreateHash;
        return VISE_OK;
    }
    const uint64_t hash = FindNativeHash(n);
    if (hash == 0u) return VISE_ERR_NOT_FOUND;
    *out_hash = hash;
    return VISE_OK;
}

// ---- Slots we do not implement yet (standalone host) ----
vise_status_t VISE_CALL InvokeInterface(void* ctx, uint32_t type_id, uint32_t method_slot,
                                        vise_native_ctx_v1* call)
{
    (void)ctx; (void)type_id; (void)method_slot; (void)call;
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL RegisterUi(void* ctx, vise_str_view_t tab_name, vise_ui_fn fn, void* user,
                                   vise_handle_t* out)
{
    (void)ctx; (void)tab_name; (void)fn; (void)user;
    if (out) *out = vise_handle_t{};
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL UnregisterUi(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL SubscribeEvent(void* ctx, vise_str_view_t name, vise_event_fn fn, void* user,
                                       vise_handle_t* out)
{
    (void)ctx; (void)name; (void)fn; (void)user;
    if (out) *out = vise_handle_t{};
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL UnsubscribeEvent(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL EmitEvent(void* ctx, vise_str_view_t name, vise_str_view_t payload, uint32_t flags)
{
    (void)ctx; (void)name; (void)payload; (void)flags;
    return VISE_OK;
}

vise_status_t VISE_CALL RegisterScript(void* ctx, vise_script_fn fn, void* user, vise_handle_t* out)
{
    (void)ctx; (void)fn; (void)user;
    if (out) *out = vise_handle_t{};
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL UnregisterScript(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL ScriptWait(void* ctx, double ms) { (void)ctx; (void)ms; return VISE_ERR_UNAVAILABLE; }

vise_status_t VISE_CALL RegisterPauseEntry(void* ctx, const vise_pause_entry_desc_v1* desc,
                                           vise_handle_t* out)
{
    (void)ctx; (void)desc;
    if (out) *out = vise_handle_t{};
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL UnregisterPauseEntry(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL SetPausePageActive(void* ctx, vise_handle_t handle, int32_t active)
{
    (void)ctx; (void)handle; (void)active;
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL ReturnToPauseEntry(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL RegisterHook(void* ctx, const vise_hook_desc_v1* desc, vise_handle_t* out)
{
    (void)ctx; (void)desc;
    if (out) *out = vise_handle_t{};
    return VISE_ERR_NOT_SUPPORTED;
}

vise_status_t VISE_CALL UnregisterHook(void* ctx, vise_handle_t handle) { (void)ctx; (void)handle; return VISE_OK; }

vise_status_t VISE_CALL ReadLog(void* ctx, uint64_t after_sequence, vise_log_line_fn fn, void* user,
                                uint64_t* out_last_sequence)
{
    (void)ctx; (void)fn; (void)user;
    if (out_last_sequence) *out_last_sequence = after_sequence;
    return VISE_OK;
}

void FillApi()
{
    vise_host_api_v1& api = g_host.api;
    api.size = sizeof(vise_host_api_v1);
    api.abi_major = VISE_ABI_MAJOR;
    api.abi_minor = VISE_ABI_MINOR;
    api.ctx = &g_host;

    api.log = &HostLog;
    api.register_tick = &RegisterTick;
    api.unregister_tick = &UnregisterTick;
    api.query_capability = &QueryCapability;
    api.register_ui = &RegisterUi;
    api.unregister_ui = &UnregisterUi;
    api.invoke_native = &InvokeNative;
    api.invoke_interface = &InvokeInterface;
    api.resolve_native_name = &ResolveNativeName;
    api.is_menu_open = &IsMenuOpen;
    api.target_image = &TargetImage;
    api.subscribe_event = &SubscribeEvent;
    api.unsubscribe_event = &UnsubscribeEvent;
    api.emit_event = &EmitEvent;
    api.register_script = &RegisterScript;
    api.unregister_script = &UnregisterScript;
    api.script_wait = &ScriptWait;
    api.register_hud = &RegisterHud;
    api.unregister_hud = &UnregisterHud;
    api.register_key = &RegisterKey;
    api.unregister_key = &UnregisterKey;
    api.register_pause_entry = &RegisterPauseEntry;
    api.unregister_pause_entry = &UnregisterPauseEntry;
    api.set_pause_page_active = &SetPausePageActive;
    api.return_to_pause_entry = &ReturnToPauseEntry;
    api.register_hook = &RegisterHook;
    api.unregister_hook = &UnregisterHook;
    api.read_log = &ReadLog;
}

// One-shot telemetry flags: prove whether each hooked native fires, whether a
// cycle ever runs, and whether keyboard polling sees anything. Start false so
// the FIRST hit logs: exchange returns the old value (false -> log once).
std::atomic<bool> g_ped_first{false};
std::atomic<bool> g_timer_first{false};
std::atomic<bool> g_cycle_first{false};
std::atomic<bool> g_key_first{false};

// ---- Keyboard edge polling ----
// The virtual-key codes we forward to the key callback. Covers navigation,
// letter/digit entry for rebinds, and the modifier keys.
const uint32_t kWatchedKeys[] = {
    0x08, // BACKSPACE
    0x09, // TAB
    0x0D, // ENTER
    0x10, // SHIFT
    0x11, // CONTROL
    0x12, // MENU (ALT)
    0x1B, // ESC
    0x20, // SPACE
    0x21, // PAGEUP
    0x22, // PAGEDOWN
    0x23, // END
    0x24, // HOME
    0x25, // LEFT
    0x26, // UP
    0x27, // RIGHT
    0x28, // DOWN
    0x2D, // INSERT
    0x2E, // DELETE
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,           // 0-9
    0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D,
    0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, // A-Z
    0x5B, 0x5C, 0x5D, // LWIN, RWIN, APPS
    0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,           // NUMPAD 0-9
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B // F1-F12
};

uint32_t ReadModifiers()
{
    uint32_t mods = 0;
    if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) mods |= VISE_KEY_MOD_SHIFT;
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0) mods |= VISE_KEY_MOD_CTRL;
    if ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) mods |= VISE_KEY_MOD_ALT;
    return mods;
}

void PollKeyboard()
{
    auto& self = g_host;
    if (!self.key_fn) return;
    const uint32_t mods = ReadModifiers();
    for (const uint32_t vk : kWatchedKeys) {
        const bool down = (GetAsyncKeyState(static_cast<int>(vk)) & 0x8000) != 0;
        if (down == self.key_down[vk])
            continue;
        self.key_down[vk] = down;
        if (down && !g_key_first.exchange(true, std::memory_order_relaxed)) {
            char msg[80];
            const int n = std::snprintf(msg, sizeof(msg),
                                        "keyboard alive: first key down vk 0x%02llX thread %llu",
                                        static_cast<unsigned long long>(vk),
                                        static_cast<unsigned long long>(GetCurrentThreadId()));
            if (n > 0)
                LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
        }
        self.key_fn(self.key_user, vk, down ? 1 : 0, mods);
    }
}

// ---- Image probe ----
// The native RVAs belong to the TITLE image, which the runner maps into the
// process as a module (a prepared DLL copy of the console exe). The process
// main module is the runner's own host exe, so GetModuleHandleW(nullptr) is
// the WRONG base: host_base + title_rva lands in a data page and AVs on
// execute (the crash this probe replaced).
//
// Strategy: score every loaded module against the natives table — how many
// probe native RVAs land inside one of its executable sections. A module with
// any hit wins; console fingerprints (.xbld/.retplne/.voltbl) and image size
// only break ties. The winner provides the base and the executable ranges
// used by InvokeNative's guard.
struct ProbeModule {
    uint64_t base = 0;
    uint64_t size = 0;
    uint32_t timestamp = 0;
    bool console = false;
    int validated = 0;
    std::vector<std::pair<uint64_t, uint64_t>> exec_ranges;
    char name[64] = {};
};

// Probe natives (all present in the 1.0.2.1 natives table).
const uint64_t kProbeHashes[] = {
    0xBE0F39BFDF49C015ULL,  // PLAYER::PLAYER_ID
    0x6C660BB25792A0F9ULL,  // ENTITY::GET_ENTITY_COORDS
    0xD1F0E9882BD42914ULL,  // ENTITY::DOES_ENTITY_EXIST
    0xF467A691A6ACDFDFULL,  // CAMERA::GET_GAMEPLAY_CAM_COORD
    0xA7D6A859FDAD2D4AULL,  // CAMERA::GET_GAMEPLAY_CAM_ROT
    0x58807E9B3CC54789ULL,  // PED::GET_CLOSEST_PED
};

bool ParsePeImage(uint64_t base, ProbeModule& out)
{
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    out.base = base;
    out.size = nt->OptionalHeader.SizeOfImage;
    out.timestamp = nt->FileHeader.TimeDateStamp;
    const auto* sections = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const IMAGE_SECTION_HEADER& sec = sections[i];
        char sec_name[9] = {};
        std::memcpy(sec_name, sec.Name, 8);
        if (std::strcmp(sec_name, ".xbld") == 0 || std::strcmp(sec_name, ".retplne") == 0 ||
            std::strcmp(sec_name, ".voltbl") == 0)
            out.console = true;
        if ((sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            uint64_t vsize = sec.Misc.VirtualSize;
            if (vsize == 0) vsize = sec.SizeOfRawData;
            if (vsize != 0)
                out.exec_ranges.emplace_back(sec.VirtualAddress, sec.VirtualAddress + vsize);
        }
    }
    return true;
}

bool ProbeImage()
{
    ProbeModule modules[512];
    int count = 0;
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    for (BOOL ok = Module32FirstW(snap, &me); ok != FALSE; ok = Module32NextW(snap, &me)) {
        if (count >= 512) break;
        const uint64_t base = reinterpret_cast<uint64_t>(me.modBaseAddr);
        if (base == 0) continue;
        ProbeModule& m = modules[count];
        m = ProbeModule{};
        if (!ParsePeImage(base, m)) continue;
        WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, m.name, sizeof(m.name), nullptr, nullptr);
        ++count;
    }
    CloseHandle(snap);
    if (count == 0) return false;

    const int probe_total = static_cast<int>(sizeof(kProbeHashes) / sizeof(kProbeHashes[0]));
    ProbeModule* best = nullptr;
    for (int i = 0; i < count; ++i) {
        ProbeModule& m = modules[i];
        for (int p = 0; p < probe_total; ++p) {
            const uint64_t rva = FindNativeRva(kProbeHashes[p]);
            if (rva == 0 || rva >= m.size) continue;
            for (const auto& range : m.exec_ranges)
                if (rva >= range.first && rva < range.second) {
                    ++m.validated;
                    break;
                }
        }
        if (!best) {
            best = &m;
            continue;
        }
        if (m.validated > best->validated ||
            (m.validated == best->validated &&
             ((m.console && !best->console) ||
              (m.console == best->console && m.size > best->size))))
            best = &m;
    }
    if (!best || best->validated == 0) return false;

    g_host.image_base = best->base;
    g_host.image_size = best->size;
    g_host.coff_timestamp = best->timestamp;
    g_host.exec_ranges = best->exec_ranges;

    char msg[384];
    const int n = std::snprintf(msg, sizeof(msg),
                                "game image \"%s\" at 0x%llX size 0x%llX: %d/%d probe natives "
                                "executable%s",
                                best->name, static_cast<unsigned long long>(best->base),
                                static_cast<unsigned long long>(best->size), best->validated,
                                probe_total, best->console ? " (console layout)" : "");
    if (n > 0)
        LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
    return true;
}

void ProbeImageWithRetry()
{
    for (int attempt = 0; attempt < 10; ++attempt) {
        if (ProbeImage()) return;
        if (g_host.quit.load(std::memory_order_relaxed)) return;
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    const char* msg = "title image not found: natives disabled this session "
                      "(inject after the game has finished starting)";
    LogLine("[2Fast:ERROR] ", { msg, std::strlen(msg) });
}

// Find the game's vehicle create queue submit function with the VISE profile
// pattern, once the title image is up. The real VISE host registers
// VISE::_CREATE_VEHICLE only when this succeeds; the standalone host does the
// same, so Spawn stays unavailable until the pattern is found.
void LocateVehicleCreateSubmit()
{
    if (g_host.image_base == 0u)
        return;
    const uint64_t rva = fast::vise::FindVehicleCreateSubmit(g_host.exec_ranges, g_host.image_base,
                                                              g_host.image_size);
    if (rva == 0u) {
        const char* msg = "vehicle create submit not found: Spawn stays unavailable this session";
        LogLine("[2Fast:WARN ] ", { msg, std::strlen(msg) });
        return;
    }
    g_host.create_submit_rva = rva;
    char text[160];
    const int n = std::snprintf(text, sizeof(text),
                                "vehicle create submit found at rva 0x%llX: Spawn enabled",
                                static_cast<unsigned long long>(rva));
    if (n > 0)
        LogLine("[2Fast:INFO ] ", { text, static_cast<size_t>(n) });
}

// ---- Game-thread cycle drive ----
// Natives that touch script state reach the caller's script through a TLS hop
// (gs:[0x58] -> structure -> +0x1478). A bare worker thread has no current
// script, so such natives dereference null and fault (the NETWORK_SET_SCRIPT_
// IS_SAFE_FOR_NETWORK_GAME access violation). ViceHook drives its tick from
// the game's own thread; we do the same by hooking PLAYER::PLAYER_PED_ID,
// which script code calls every frame: the first thread that hits it with a
// real script current owns the menu cycle, everyone else passes through.
using TrampolineFn = void (*)(void*);
TrampolineFn g_trampoline = nullptr;        // replays PLAYER::PLAYER_PED_ID's stolen bytes
TrampolineFn g_trampoline_timer = nullptr;  // replays MISC::GET_GAME_TIMER's stolen bytes
std::atomic<uint64_t> g_cycle_thread{0};
std::atomic<bool> g_cycle_busy{false};
std::atomic<int64_t> g_cycle_last_ms{0};
std::atomic<bool> g_cycle_on{true};
std::atomic<uint64_t> g_cycles{0};
std::atomic<int64_t> g_cycle_start_ms{0};       // when the busy cycle started
std::atomic<uint64_t> g_cycle_stuck_thread{0};  // thread holding the busy cycle
std::atomic<bool> g_stuck_logged{false};        // log one force-release per episode
std::atomic<uint64_t> g_cycle_gen{0};           // bumped on every force-release; a stale
                                                // cycle must not release a newer owner's flag
constexpr int64_t kCycleStuckMs = 4000;         // older than this: a game call blocked

int64_t NowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// The game's script block lives in one of the thread's TLS slots: gs:[0x58]
// is the TLS array pointer, and the block for the current script sits in some
// slot whose +0x1478 holds the context (the slot moves between builds and
// layers, so scan all 128 like CptnTrainer does). A block only counts when
// +0x1478 holds a context whose vtable points inside the title image.
bool HasScriptCurrent() noexcept
{
    __try {
        const uint64_t tls = __readgsqword(0x58);
        if (tls == 0) return false;
        const uint64_t base = g_host.image_base;
        if (base == 0) return false;
        for (uint32_t slot = 0; slot < 128; ++slot) {
            const uint64_t block = *reinterpret_cast<const uint64_t*>(tls + 8ull * slot);
            if (block == 0) continue;
            const uint64_t ctx = *reinterpret_cast<const uint64_t*>(block + 0x1478);
            if (ctx == 0) continue;
            const uint64_t vt = *reinterpret_cast<const uint64_t*>(ctx);
            if (vt >= base && vt < base + 0x10000000) return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// One menu cycle: game tick, overlay draw, keyboard poll. Runs on the cycle
// thread (the game's thread via the hook) or the worker when the hook is down.
void RunCycle()
{
    if (!g_cycle_on.load(std::memory_order_relaxed)) return;
    // Tell the plugin whether this cycle's thread can reach script state.
    // Gameplay natives read the caller's script through TLS and fault without
    // it; the plugin gates those actions on this flag. TryCyclePaced keeps one
    // cycle running at a time, so the value stays true for this thread's reads.
    fast::vise::script_current.store(HasScriptCurrent(), std::memory_order_relaxed);
    const int64_t now = NowMs();
    const int64_t prev = g_cycle_last_ms.exchange(now, std::memory_order_relaxed);
    const double dt = prev != 0 ? static_cast<double>(now - prev) / 1000.0 : 0.0;

    // A fault inside the cycle (tick, hud, keyboard) is logged and swallowed
    // instead of silently killing the process.
    __try {
        if (g_host.tick_fn)
            g_host.tick_fn(g_host.tick_user, dt);

        if (g_host.hud_fn && g_host.renderer.ensure_window()) {
            const vise_draw_api_v1& draw = g_host.renderer.begin_frame();
            g_host.hud_fn(g_host.hud_user, &draw);
            g_host.renderer.present();
        }

        PollKeyboard();
    } __except (CycleFaultFilter(GetExceptionInformation())) {
    }

    g_cycles.fetch_add(1, std::memory_order_relaxed);
}

// One menu cycle on this thread, at most once per frame window, never nested.
// Used by the hook detours and by the worker's degraded fallback alike.
void TryCyclePaced()
{
    bool idle = false;
    if (!g_cycle_busy.compare_exchange_strong(idle, true, std::memory_order_relaxed)) {
        // A cycle whose game call blocks never returns, and its busy flag
        // freezes every other driver. Force it free once it has held for too
        // long so the menu survives; the stuck thread may still finish later.
        const int64_t started = g_cycle_start_ms.load(std::memory_order_relaxed);
        if (started != 0 && NowMs() - started > kCycleStuckMs) {
            g_cycle_busy.store(false, std::memory_order_relaxed);
            g_cycle_gen.fetch_add(1, std::memory_order_relaxed);
            if (!g_stuck_logged.exchange(true, std::memory_order_relaxed)) {
                char msg[128];
                const int n = std::snprintf(msg, sizeof(msg),
                    "menu cycle held over %lld ms on thread %llu; force-released, a game call may have blocked",
                    static_cast<long long>(kCycleStuckMs),
                    static_cast<unsigned long long>(
                        g_cycle_stuck_thread.load(std::memory_order_relaxed)));
                if (n > 0)
                    LogLine("[2Fast:WARN ] ", { msg, static_cast<size_t>(n) });
            }
        }
        return;
    }
    g_cycle_start_ms.store(NowMs(), std::memory_order_relaxed);
    const uint64_t my_gen = g_cycle_gen.load(std::memory_order_relaxed);
    g_cycle_stuck_thread.store(GetCurrentThreadId(), std::memory_order_relaxed);
    const int64_t now = NowMs();
    if (now - g_cycle_last_ms.load(std::memory_order_relaxed) >= 6)
        RunCycle();
    // A force-release while we ran bumped the generation: a newer owner holds
    // the flag now, so releasing here would let another cycle stack on top of
    // that owner and race the game's script state.
    if (g_cycle_gen.load(std::memory_order_relaxed) == my_gen) {
        g_cycle_stuck_thread.store(0, std::memory_order_relaxed);
        g_stuck_logged.store(false, std::memory_order_relaxed);
        g_cycle_busy.store(false, std::memory_order_relaxed);
    }
}

// Shared entry of the installed native hooks: rcx carries the native call
// context. Runs the menu cycle on this thread only when it owns the drive and
// a script current exists, then the original handler runs via the trampoline.
void CycleFromHook(void* ctx, const char* label, std::atomic<bool>& first,
                   TrampolineFn tramp)
{
    if (!first.exchange(true, std::memory_order_relaxed)) {
        char msg[128];
        const int n = std::snprintf(msg, sizeof(msg),
                                    "%s detour alive: thread %llu, script current %d",
                                    label,
                                    static_cast<unsigned long long>(GetCurrentThreadId()),
                                    HasScriptCurrent() ? 1 : 0);
        if (n > 0)
            LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
    }
    if (!g_cycle_on.load(std::memory_order_relaxed)) {
        tramp(ctx);
        return;
    }
    const uint64_t self_thread = GetCurrentThreadId();
    const uint64_t owner = g_cycle_thread.load(std::memory_order_relaxed);
    if (owner != self_thread) {
        if (owner != 0) {
            // The owning thread stopped cycling (it died or parked): hand the
            // cycle over after half a second of silence, else pass through.
            if (NowMs() - g_cycle_last_ms.load(std::memory_order_relaxed) <= 500) {
                tramp(ctx);
                return;
            }
            uint64_t stale = owner;
            g_cycle_thread.compare_exchange_strong(stale, 0, std::memory_order_relaxed);
        }
        if (!HasScriptCurrent()) {
            tramp(ctx);
            return;
        }
        uint64_t expected = 0;
        if (!g_cycle_thread.compare_exchange_strong(expected, self_thread,
                                                    std::memory_order_relaxed)) {
            tramp(ctx);
            return;
        }
    }
    if (!g_cycle_first.exchange(true, std::memory_order_relaxed)) {
        char msg[80];
        const int n = std::snprintf(msg, sizeof(msg), "menu cycle first run on thread %llu",
                                    static_cast<unsigned long long>(self_thread));
        if (n > 0)
            LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
    }
    TryCyclePaced();
    tramp(ctx);
}

void PlayerPedDetour(void* ctx)
{
    CycleFromHook(ctx, "PLAYER::PLAYER_PED_ID", g_ped_first, g_trampoline);
}

void GameTimerDetour(void* ctx)
{
    CycleFromHook(ctx, "MISC::GET_GAME_TIMER", g_timer_first, g_trampoline_timer);
}

// Installs one entry hook on a native handler: the first `steal` bytes move
// into a trampoline, the entry gets a jump to a relay (mov rax,<detour>;
// jmp rax — rel32 reach), and the detour replays the trampoline afterwards.
// `expected` must match the live bytes so the stolen span ends on an
// instruction boundary; the rebuilt trampoline address goes to *out_trampoline.
bool InstallNativeHook(uint64_t hash, const uint8_t* expected, size_t steal,
                       const void* detour, TrampolineFn* out_trampoline,
                       const char* label)
{
    const uint64_t rva = FindNativeRva(hash);
    if (rva == 0 || g_host.image_base == 0 || g_host.image_size == 0) return false;
    auto* handler = reinterpret_cast<uint8_t*>(g_host.image_base + rva);

    if (std::memcmp(handler, expected, steal) != 0) return false;

    // One near-image block holds the relay and the trampoline (stolen bytes ->
    // back into the handler through an adjacent absolute pointer, so module
    // distance never matters).
    uint8_t* block = nullptr;
    const uint64_t base = g_host.image_base;
    const uint64_t size = g_host.image_size;
    const int64_t offsets[] = {
        static_cast<int64_t>(size) + 0x200000,  static_cast<int64_t>(size) + 0x2000000,
        static_cast<int64_t>(size) + 0x8000000, static_cast<int64_t>(size) + 0x10000000,
        -0x4000000,                             -0x10000000,
        -0x20000000,
    };
    for (const int64_t off : offsets) {
        void* attempt = VirtualAlloc(reinterpret_cast<void*>(base + off), 128,
                                     MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (attempt != nullptr) {
            block = static_cast<uint8_t*>(attempt);
            break;
        }
    }
    if (block == nullptr) return false;

    uint8_t* relay = block; // mov rax, <detour>; jmp rax
    relay[0] = 0x48;
    relay[1] = 0xB8;
    const uint64_t detour_addr = reinterpret_cast<uint64_t>(detour);
    std::memcpy(relay + 2, &detour_addr, 8);
    relay[10] = 0xFF;
    relay[11] = 0xE0;

    uint8_t* tramp = block + 32; // stolen bytes; jmp [rip+0]
    std::memcpy(tramp, handler, steal);
    tramp[steal] = 0xFF;
    tramp[steal + 1] = 0x25;
    const int32_t disp = 0; // the pointer sits directly after the jmp
    std::memcpy(tramp + steal + 2, &disp, 4);
    const uint64_t back = g_host.image_base + rva + steal;
    std::memcpy(tramp + steal + 6, &back, 8);

    DWORD old_prot = 0;
    if (!VirtualProtect(handler, 5, PAGE_EXECUTE_READWRITE, &old_prot)) {
        VirtualFree(block, 0, MEM_RELEASE);
        return false;
    }
    handler[0] = 0xE9;
    const int32_t fwd = static_cast<int32_t>(reinterpret_cast<uint64_t>(relay) -
                                             (reinterpret_cast<uint64_t>(handler) + 5));
    std::memcpy(handler + 1, &fwd, 4);
    VirtualProtect(handler, 5, old_prot, &old_prot);
    FlushInstructionCache(GetCurrentProcess(), handler, 5);
    FlushInstructionCache(GetCurrentProcess(), block, 128);

    *out_trampoline = reinterpret_cast<TrampolineFn>(tramp);

    char msg[192];
    const int n = std::snprintf(msg, sizeof(msg),
                                "%s hooked at image+0x%llX: menu cycle can run on the game thread",
                                label, static_cast<unsigned long long>(rva));
    if (n > 0)
        LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
    return true;
}

bool SetupTickHooks()
{
    bool any = false;

    // PLAYER::PLAYER_PED_ID: scripts call it every frame, so it is the
    // preferred tick source. The detour steals the first 11 bytes of the known
    // prologue (push rsi/rdi/rbx; sub rsp,0x30; cmp dword [rcx+0x10],0).
    constexpr uint64_t kPlayerPedId = 0x6471F11FF69D8A77ULL;
    static const uint8_t kPedPrologue[11] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC,
                                              0x30, 0x83, 0x79, 0x10, 0x00};
    if (InstallNativeHook(kPlayerPedId, kPedPrologue, 11, &PlayerPedDetour,
                          &g_trampoline, "PLAYER::PLAYER_PED_ID"))
        any = true;

    // Vicehook B53: a runner can run the game without any script calling
    // PLAYER_PED_ID (the tick hook then never fires). GET_GAME_TIMER is called
    // nearly every frame by nearly all scripts, so hook it as a second tick
    // source. Its prologue (push rsi; sub rsp,0x20; cmp dword [rcx+0x10],0)
    // gives a clean 9-byte steal.
    constexpr uint64_t kGameTimer = 0x582C0998B0981713ULL;
    static const uint8_t kTimerPrologue[9] = {0x56, 0x48, 0x83, 0xEC, 0x20,
                                              0x83, 0x79, 0x10, 0x00};
    if (InstallNativeHook(kGameTimer, kTimerPrologue, 9, &GameTimerDetour,
                          &g_trampoline_timer, "MISC::GET_GAME_TIMER"))
        any = true;

    return any;
}

void ComputeLogPath()
{
    HMODULE self_mod = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&ComputeLogPath), &self_mod);
    if (!self_mod) return;
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(self_mod, path, MAX_PATH);
    std::wstring wpath(path);
    const size_t slash = wpath.find_last_of(L"\\/");
    if (slash != std::wstring::npos) wpath.resize(slash);
    wpath += L"\\2fast_selfhost.log";

    char buf[4096];
    const int n = WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, buf, sizeof(buf), nullptr, nullptr);
    if (n > 0) g_log_path.assign(buf, static_cast<size_t>(n));
}

// ---- Worker thread ----
void WorkerMain()
{
    using namespace std::chrono;

    ComputeLogPath();
    ProbeImageWithRetry();
    LocateVehicleCreateSubmit();

    constexpr std::string_view kBootLine = "self-host starting, build " FAST_GAME_BUILD;
    LogLine("[2Fast:INFO ] ", { kBootLine.data(), kBootLine.size() });

    const auto boot = fast::vise::plugin_init(&g_host.api);
    if (boot != VISE_OK) {
        LogLine("[2Fast:ERROR] ", { "plugin_init failed", 18 });
        g_host.running = false;
        return;
    }

    if (SetupTickHooks()) {
        // The hooks drive cycles on the game's thread; the worker waits, but
        // watches the silence: if no cycle ever runs (a runner whose scripts
        // call neither hooked native), drive from here after 20 seconds.
        const int64_t installed = NowMs();
        bool degraded = false;
        int64_t beat = installed;
        while (!g_host.quit.load(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            if (!degraded && g_cycle_last_ms.load(std::memory_order_relaxed) == 0 &&
                NowMs() - installed >= 20000) {
                degraded = true;
                const char* warn = "no cycle in 20s: worker-driven cycle fallback; "
                                   "gameplay waits for the game's script thread";
                LogLine("[2Fast:WARN ] ", { warn, std::strlen(warn) });
            }
            if (degraded) {
                // Hand the cycle to the game thread as soon as the hooks are
                // driving again. A worker cycle carries no script context, so
                // its gameplay natives fault; the worker only fills the gap
                // while the hook is silent.
                const uint64_t owner = g_cycle_thread.load(std::memory_order_relaxed);
                const bool hook_live = owner != 0 &&
                                       NowMs() - g_cycle_last_ms.load(std::memory_order_relaxed) <= 500;
                if (!hook_live) {
                    const auto frame_start = steady_clock::now();
                    TryCyclePaced();
                    const auto spent = steady_clock::now() - frame_start;
                    if (spent < milliseconds(8))
                        std::this_thread::sleep_for(milliseconds(8) - spent);
                }
            }
            // Heartbeat: proves the worker is alive and shows whether cycles
            // run, so a silent death can be told apart from a stuck one.
            if (!g_host.quit.load(std::memory_order_relaxed) && NowMs() - beat >= 30000) {
                beat = NowMs();
                char msg[128];
                const int n = std::snprintf(msg, sizeof(msg), "worker alive: %llu cycles, degraded=%d",
                                            static_cast<unsigned long long>(
                                                g_cycles.load(std::memory_order_relaxed)),
                                            degraded ? 1 : 0);
                if (n > 0)
                    LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
            }
        }
    } else {
        const char* warn = "hook unavailable: worker-driven cycle; "
                           "gameplay waits for a script context";
        LogLine("[2Fast:WARN ] ", { warn, std::strlen(warn) });
        int64_t beat = NowMs();
        while (!g_host.quit.load(std::memory_order_relaxed)) {
            const auto frame_start = steady_clock::now();
            TryCyclePaced();
            const auto spent = steady_clock::now() - frame_start;
            if (spent < milliseconds(8))
                std::this_thread::sleep_for(milliseconds(8) - spent);
            if (!g_host.quit.load(std::memory_order_relaxed) && NowMs() - beat >= 30000) {
                beat = NowMs();
                char msg[96];
                const int n = std::snprintf(msg, sizeof(msg), "worker alive: %llu cycles (no hooks)",
                                            static_cast<unsigned long long>(
                                                g_cycles.load(std::memory_order_relaxed)));
                if (n > 0)
                    LogLine("[2Fast:INFO ] ", { msg, static_cast<size_t>(n) });
            }
        }
    }

    g_cycle_on.store(false, std::memory_order_relaxed);
    fast::vise::plugin_deinit(&g_host.api);
    g_host.renderer.destroy();
    LogLine("[2Fast:INFO ] ", { "self-host stopped", 17 });
    g_host.running = false;
}

} // namespace

bool install()
{
    if (g_host.running.load(std::memory_order_relaxed))
        return true;
    SetUnhandledExceptionFilter(UnhandledExceptionFilter);
    FillApi();
    g_host.quit = false;
    g_host.running = true;
    g_host.worker = std::thread(&WorkerMain);
    return true;
}

void shutdown()
{
    g_host.quit = true;
    if (g_host.worker.joinable())
        g_host.worker.join();
    g_host.running = false;
}

bool running()
{
    return g_host.running.load(std::memory_order_relaxed);
}

} // namespace fast::selfhost

// ---- DLL entry point ----
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void* reserved)
{
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(instance);
        fast::selfhost::LogLine("[2Fast:INFO ] ", { "DLL_PROCESS_ATTACH", 18 });
        fast::selfhost::install();
        break;
    case DLL_PROCESS_DETACH: {
        // reserved != 0 on a TerminateProcess-style exit, 0 on a clean exit:
        // tells a crash-kill apart from the user closing the game.
        char msg[96];
        const int n = std::snprintf(msg, sizeof(msg), "DLL_PROCESS_DETACH (reserved=%p)", reserved);
        fast::selfhost::LogLine("[2Fast:INFO ] ", { msg, n > 0 ? static_cast<size_t>(n) : 0 });
        fast::selfhost::shutdown();
        break;
    }
    default:
        break;
    }
    return TRUE;
}