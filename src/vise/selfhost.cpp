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

#include <vise.h>

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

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

    // Matched game image (the main module the DLL was injected into).
    uint64_t image_base = 0;
    uint64_t image_size = 0;
    uint32_t coff_timestamp = 0;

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
    const int n = std::snprintf(line, sizeof(line), "%.*s %.*s\n",
                                static_cast<int>(message.len) + 16, prefix,
                                static_cast<int>(message.len), message.data);
    if (n <= 0)
        return;
    OutputDebugStringA(line);
    if (g_log_path.empty())
        return;
    const std::lock_guard<std::mutex> lock(g_log_mutex);
    std::FILE* f = nullptr;
    if (fopen_s(&f, g_log_path.c_str(), "ab") == 0 && f) {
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
vise_status_t VISE_CALL InvokeNative(void* ctx, uint64_t native_hash, vise_native_ctx_v1* call)
{
    auto& self = *static_cast<SelfHost*>(ctx);
    if (!call) return VISE_ERR_INVALID_ARG;
    const uint64_t rva = FindNativeRva(native_hash);
    if (rva == 0u || self.image_base == 0u) {
        call->return_count = 0;
        return VISE_ERR_NOT_FOUND;
    }
    auto handler = reinterpret_cast<NativeHandler>(self.image_base + rva);
    GameCallContext gc{};
    gc.args = call->args;
    gc.ret = call->returns;
    gc.count = static_cast<int32_t>(call->arg_count);
    gc.retc = 4;
    handler(&gc);
    call->return_count = 4;
    return VISE_OK;
}

vise_status_t VISE_CALL ResolveNativeName(void* ctx, vise_str_view_t name, uint64_t* out_hash)
{
    (void)ctx;
    if (!out_hash) return VISE_ERR_INVALID_ARG;
    const uint64_t hash = FindNativeHash(std::string_view(name.data, name.len));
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
        self.key_fn(self.key_user, vk, down ? 1 : 0, mods);
    }
}

// ---- Image probe ----
void ProbeImage()
{
    const HMODULE main = GetModuleHandleW(nullptr);
    if (!main) return;
    const auto base = reinterpret_cast<uint64_t>(main);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    g_host.image_base = base;
    g_host.image_size = nt->OptionalHeader.SizeOfImage;
    g_host.coff_timestamp = nt->FileHeader.TimeDateStamp;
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
    ProbeImage();

    LogLine("[2Fast:INFO ] ", { "self-host starting, build " FAST_GAME_BUILD, sizeof(FAST_GAME_BUILD) - 1 });

    const auto boot = fast::vise::plugin_init(&g_host.api);
    if (boot != VISE_OK) {
        LogLine("[2Fast:ERROR] ", { "plugin_init failed", 18 });
        g_host.running = false;
        return;
    }

    auto last_tick = steady_clock::now();
    while (!g_host.quit.load(std::memory_order_relaxed)) {
        const auto frame_start = steady_clock::now();

        // Game logic tick (invokes natives).
        if (g_host.tick_fn) {
            const double dt = duration<double>(frame_start - last_tick).count();
            g_host.tick_fn(g_host.tick_user, dt);
            last_tick = frame_start;
        }

        // Overlay draw (must NOT invoke natives; the renderer owns the window).
        if (g_host.hud_fn && g_host.renderer.ensure_window()) {
            const vise_draw_api_v1& draw = g_host.renderer.begin_frame();
            g_host.hud_fn(g_host.hud_user, &draw);
            g_host.renderer.present();
        }

        PollKeyboard();

        // Pace at ~8 ms (125 Hz); CptnTrainer's budget.
        const auto spent = steady_clock::now() - frame_start;
        if (spent < milliseconds(8))
            std::this_thread::sleep_for(milliseconds(8) - spent);
    }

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
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void* /*reserved*/)
{
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(instance);
        fast::selfhost::install();
        break;
    case DLL_PROCESS_DETACH:
        fast::selfhost::shutdown();
        break;
    default:
        break;
    }
    return TRUE;
}