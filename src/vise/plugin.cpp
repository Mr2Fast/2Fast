#include "controls.hpp"
#include "gameplay/aim/aimbot.hpp"
#include "gameplay/loadout/giver.hpp"
#include "gameplay/toggles.hpp"
#include "gameplay/tools.hpp"
#include "gameplay/online/players.hpp"
#include "gameplay/vehicle/spawn/spawner.hpp"
#include "input/dualsense.hpp"
#include "input/gamepad.hpp"
#include "menu/overlay.hpp"
#include "menu/render/esp.hpp"
#include "platform/platform.hpp"
#include "plugin.hpp"
#include "preview/store/store.hpp"
#include "update/install.hpp"
#include "update/updater.hpp"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

static_assert(VISE_ABI_MAJOR == FAST_VISE_ABI_MAJOR && VISE_ABI_MINOR == FAST_VISE_ABI_MINOR);
static_assert(std::string_view(FAST_GAME_BUILD) == std::string_view(vise::natives::kBuild));

namespace {

using fast::Action;
using fast::Command;
using fast::Prompts;
using fast::ToolResult;

// Names for the eight rebindable keys, indexed like Preferences::keys.
constexpr std::string_view key_action_names[] = {"open", "up", "down", "left", "right", "select", "back", "pin"};

enum class Panel { closed, requested, visible };

struct Session {
    vise::Host host;
    vise_handle_t tick{}, hud{}, key{};
    bool offline = false;
    bool first_tick = true;
    fast::Menu menu;
    fast::Gameplay gameplay;
    fast::Toggles toggles;
    fast::Aimbot aimbot;
    fast::Spawner spawner;
    fast::loadout::Giver giver;
    fast::Navigation navigation;
    fast::MenuButtons buttons;
    bool warned_controls = false;
    std::uint64_t pad_id = 0;
    bool polling = false;
    std::uint64_t save_at = 0;
    std::uint64_t online_at = 0;
    std::uint64_t tick_beat = 0;
    bool network_safe = false;
    bool online_seen = false;
    bool online_probe = false;
    bool online_fastermp = false;
    std::uint32_t online_count = 0;
    std::unique_ptr<fast::update::Updater> updater;
};

class TypedLetters {
public:
    void push(char letter) noexcept
    {
        std::lock_guard guard(lock);
        if (count < letters.size())
            letters[count++] = letter;
    }

    void clear() noexcept
    {
        std::lock_guard guard(lock);
        count = 0;
    }

    template <typename Use>
    void drain(Use&& use) noexcept
    {
        std::array<char, 32> taken;
        std::size_t taken_count = 0;
        {
            std::lock_guard guard(lock);
            taken = letters;
            taken_count = count;
            count = 0;
        }
        for (std::size_t i = 0; i < taken_count; ++i)
            use(taken[i]);
    }

private:
    std::mutex lock;
    std::array<char, 32> letters{};
    std::size_t count = 0;
};

Session session;
TypedLetters typed;
std::atomic<bool> typing{false};
std::atomic<Panel> panel{Panel::closed};
std::atomic<bool> auto_open{false};
std::atomic<fast::Menu> display{};
fast::Overlay overlay;
std::atomic<Action> keyboard{Action::none};
std::atomic<std::uint32_t> raw_key{0};
std::atomic<std::uint64_t> last_frame{0};
std::atomic<std::uint64_t> last_tick{0};
constexpr std::uint64_t frame_timeout_ms = 500;

std::atomic<bool> no_context_logged{false};

// Gameplay natives reach the caller's script through thread-local state, so
// they fault on a cycle thread that has none: a degraded worker cycle, or a
// game that has not finished loading. Every native-touching action checks
// this first and waits — saying why once — instead of faulting silently.
bool has_script_context() noexcept
{
    return fast::vise::script_current.load(std::memory_order_relaxed);
}

void note_missing_context()
{
    if (!no_context_logged.exchange(true))
        session.host.log(VISE_LOG_WARN,
            "2Fast: no script context yet - the game is still loading or paused; gameplay actions wait for it");
}

char letter_for(std::uint32_t key, std::uint32_t modifiers) noexcept
{
    const bool shift = (modifiers & VISE_KEY_MOD_SHIFT) != 0;
    if (key >= 'A' && key <= 'Z')
        return static_cast<char>(shift ? key : key - 'A' + 'a');
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
        return static_cast<char>('0' + key - VK_NUMPAD0);
    if (shift)
        return 0;
    if (key >= '0' && key <= '9')
        return static_cast<char>(key);
    switch (key) {
    case VK_SPACE: return ' ';
    case VK_OEM_7: return '\'';
    case VK_OEM_MINUS: return '-';
    default: return 0;
    }
}

void VISE_CALL on_key(void*, std::uint32_t key, std::int32_t down, std::uint32_t modifiers)
{
    if (!down || (modifiers & VISE_KEY_MOD_ALT))
        return;

    const bool repeat = (modifiers & VISE_KEY_MOD_REPEAT) != 0;
    const auto& keys = session.menu.preferences.keys;

    // Rebind capture: swallow the next key and let the tick thread bind it.
    if (session.menu.capturing != 255 && panel == Panel::visible) {
        raw_key = key;
        return;
    }

    if (key == keys[0] && !repeat) {
        Panel expected = Panel::closed;
        const bool opening =
            fast::focused() && panel.compare_exchange_strong(expected, Panel::requested);
        if (!opening) {
            panel = Panel::closed;
            auto_open = false; // Insert also cancels a pending auto-open request
        }
        session.host.log(VISE_LOG_INFO,
                         opening ? "2Fast: Insert requested the menu"
                                 : "2Fast: Insert closed the menu");
        return;
    }
    if (panel != Panel::visible)
        return;
    if (typing) {
        if (key == keys[6]) {
            typed.push(repeat ? fast::erase_only : '\b');
            return;
        }
        if (const char letter = letter_for(key, modifiers)) {
            typed.push(letter);
            return;
        }
    }
    if (key == keys[1]) {
        keyboard = Action::up;
    } else if (key == keys[2]) {
        keyboard = Action::down;
    } else if (key == keys[3]) {
        keyboard = Action::left;
    } else if (key == keys[4]) {
        keyboard = Action::right;
    } else if (key == keys[5] && !repeat) {
        keyboard = Action::select;
    } else if (key == keys[6] && !repeat) {
        keyboard = Action::back;
    } else if (key == keys[7] && !repeat) {
        keyboard = Action::pin;
    }
}

void VISE_CALL on_hud(void*, const vise_draw_api_v1* draw)
{
    if (!fast::drawable(draw)) {
        last_frame = 0;
        panel = auto_open.load() ? Panel::requested : Panel::closed;
        return;
    }

    const auto state = panel.load();
    const auto tick_time = last_tick.load();
    const auto now = fast::now_ms();
    const auto previous = last_frame.exchange(now);
    if (state == Panel::closed) {
        overlay.hide(*draw);
        if (!session.offline && has_script_context())
            fast::ui::esp_overlay(*draw, session.host, session.menu.preferences.esp, session.menu.online);
        return;
    }
    if (!fast::focused() || (previous && now - previous > frame_timeout_ms) ||
        (state == Panel::visible && now - tick_time > frame_timeout_ms)) {
        // A pending auto-open survives an unfocused frame at injection time:
        // it waits for the game window to come back to the foreground.
        panel = auto_open.load() ? Panel::requested : Panel::closed;
        overlay.hide(*draw);
        return;
    }
    if (state == Panel::visible && panel == Panel::visible) {
        if (has_script_context())
            fast::ui::esp_overlay(*draw, session.host, session.menu.preferences.esp, session.menu.online);
        overlay.draw(*draw, display.load(), now);
    }
}

bool navigate(bool opening)
{
    session.polling = true;
    const auto pad = fast::read_gamepad();
    auto& menu = session.menu;
    if (opening) {
        session.navigation = {};
        menu.opened();
        keyboard = Action::none;
        typed.clear();
    }
    if (opening || pad.id != session.pad_id) {
        menu.prompts = pad.id ? pad.prompts : Prompts::keyboard;
        session.pad_id = pad.id;
        if (pad.id == fast::dualsense_id)
            session.host.log(VISE_LOG_INFO, "2Fast: DualSense HID input active");
        else if (pad.id)
            session.host.log(VISE_LOG_INFO, "2Fast: SDL or XInput controller active");
        else if (!opening)
            session.host.log(VISE_LOG_INFO, "2Fast: controller disconnected");
    }

    const auto controller = session.navigation.poll(pad, fast::now_ms());
    const auto key = keyboard.exchange(Action::none);
    if (key != Action::none)
        menu.prompts = Prompts::keyboard;
    else if (controller != Action::none)
        menu.prompts = pad.prompts;

    typed.drain([&](char letter) { menu.type(letter); });
    const auto previous = menu.preferences;
    if (menu.capturing != 255) {
        const std::uint32_t captured = raw_key.exchange(0);
        if (captured) {
            const std::size_t slot = menu.capturing;
            if (slot < 8) {
                menu.preferences.keys[slot] = static_cast<std::uint8_t>(captured);
                const auto name = fast::key_name(static_cast<std::uint8_t>(captured));
                char message[96];
                std::snprintf(message, sizeof(message), "2Fast: rebound %s to %.*s", key_action_names[slot].data(),
                              static_cast<int>(name.size()), name.data());
                session.host.log(VISE_LOG_INFO, message);
            }
            menu.capturing = 255;
            menu.result = ToolResult::none;
        }
    }
    const auto action = key != Action::none ? key : controller;
    const auto now = fast::now_ms();
    const bool pending = session.gameplay.pending();
    const bool has_context = has_script_context();
    if (action == Action::back || panel != Panel::visible) {
        if (has_context)
            session.gameplay.cancel(session.host);
    } else if (pending && has_context) {
        menu.result = session.gameplay.update(session.host, now);
    }
    const auto command = menu.handle(action);
    bool keep_open = true;
    switch (command.kind) {
    case Command::Kind::none:
        break;
    case Command::Kind::close:
        session.host.log(VISE_LOG_INFO, "2Fast: menu closing");
        keep_open = false;
        break;
    case Command::Kind::tool: {
        const auto name = fast::tool_name(command.tool);
        char begin[48];
        std::snprintf(begin, sizeof(begin), "2Fast: tool %.*s", static_cast<int>(name.size()), name.data());
        session.host.log(VISE_LOG_INFO, begin);
        if (!pending) {
            if (!has_context) {
                menu.result = ToolResult::unavailable;
                note_missing_context();
            } else {
                menu.result = session.gameplay.run(session.host, command.tool, command.choice, now);
                if (command.tool == fast::Tool::dump_server)
                    menu.dump = session.gameplay.dump_result();
            }
            const auto outcome = fast::result_name(menu.result);
            char message[96];
            std::snprintf(message, sizeof(message), "2Fast: %.*s -> %.*s", static_cast<int>(name.size()), name.data(),
                          static_cast<int>(outcome.size()), outcome.data());
            session.host.log(VISE_LOG_INFO, message);
        }
        break;
    }
    case Command::Kind::spawn: {
        menu.spawned = command.vehicle;
        if (!has_context) {
            menu.result = ToolResult::unavailable;
            note_missing_context();
        } else {
            menu.result = session.spawner.request(session.host, command.vehicle, menu.preferences.spawn_options, now);
        }
        const auto outcome = fast::result_name(menu.result);
        char message[96];
        std::snprintf(message, sizeof(message), "2Fast: spawn vehicle %u -> %.*s", static_cast<unsigned>(command.vehicle),
                      static_cast<int>(outcome.size()), outcome.data());
        session.host.log(VISE_LOG_INFO, message);
        break;
    }
    case Command::Kind::give: {
        const auto name = fast::tool_name(command.tool);
        char begin[48];
        std::snprintf(begin, sizeof(begin), "2Fast: give %.*s", static_cast<int>(name.size()), name.data());
        session.host.log(VISE_LOG_INFO, begin);
        if (!session.gameplay.pending()) {
            if (!has_context) {
                menu.result = ToolResult::unavailable;
                note_missing_context();
            } else {
                menu.result = session.giver.request(session.host, command.tool, command.choice, now);
            }
        }
        const auto outcome = fast::result_name(menu.result);
        char message[96];
        std::snprintf(message, sizeof(message), "2Fast: give %.*s -> %.*s", static_cast<int>(name.size()), name.data(),
                      static_cast<int>(outcome.size()), outcome.data());
        session.host.log(VISE_LOG_INFO, message);
        break;
    }
    case Command::Kind::update:
        if (session.updater)
            session.updater->install();
        break;
    case Command::Kind::cancel_update:
        if (session.updater)
            session.updater->cancel();
        break;
    }
    if (menu.result == ToolResult::spawning)
        menu.progress = static_cast<std::uint8_t>(session.spawner.progress());
    else if (menu.result == ToolResult::giving)
        menu.progress = static_cast<std::uint8_t>(session.giver.progress());
    else if (menu.result == ToolResult::downloading)
        menu.progress = menu.update.progress;
    else
        menu.progress = static_cast<std::uint8_t>(session.gameplay.progress());
    typing = menu.typing();
    if (menu.preferences != previous) {
        session.save_at = now + 350;
        if (menu.preferences.scale != previous.scale || menu.preferences.opacity != previous.opacity) {
            char message[64];
            std::snprintf(message, sizeof(message), "2Fast: ui scale %u opacity %u", menu.preferences.scale,
                          menu.preferences.opacity);
            session.host.log(VISE_LOG_INFO, message);
        } else {
            session.host.log(VISE_LOG_INFO, "2Fast: settings changed");
        }
    }
    display = menu;
    return keep_open;
}

void update_panel()
{
    const auto frame = last_frame.load();
    std::int32_t menu_open = 0;
    // While the auto-open request is pending, tolerate a missing first frame
    // (the first hud callback hasn't fired yet) and an unfocused window: the
    // request waits until the game is focused and drawing again.
    if ((frame == 0 && !auto_open.load()) ||
        (frame != 0 && fast::now_ms() - frame > frame_timeout_ms) ||
        !fast::focused() || session.host.is_menu_open(&menu_open) != VISE_OK || menu_open) {
        if (auto_open.load()) {
            panel = Panel::requested;
            return;
        }
        panel = Panel::closed;
        return;
    }

    const auto& menu = session.menu;
    const bool opening = panel == Panel::requested;
    const bool car_list = !opening && menu.car_list();
    session.buttons.capture(!opening && menu.typing() ? fast::Capture::typing
                            : car_list ? fast::Capture::car_list : fast::Capture::menu,
                            menu.preferences.keys);
    if (fast::suppress_menu_actions(session.host, car_list) != VISE_OK && !session.warned_controls) {
        session.warned_controls = true;
        session.host.log(VISE_LOG_WARN, "2Fast: some menu inputs may also trigger game actions");
    }
    if (!navigate(panel == Panel::requested)) {
        panel = Panel::closed;
        return;
    }
    last_tick = fast::now_ms();
    Panel pending = Panel::requested;
    if (panel.compare_exchange_strong(pending, Panel::visible)) {
        auto_open = false;
        session.host.log(VISE_LOG_INFO, "2Fast: menu opened");
    }
}

void save_changes()
{
    if (!session.save_at)
        return;
    session.save_at = 0;
    session.menu.save_failed = !fast::save_preferences(session.menu.preferences);
    if (session.menu.save_failed)
        session.host.log(VISE_LOG_WARN, "2Fast: could not save 2Fast.ini, keeping changes for this session");
    display = session.menu;
}

void VISE_CALL on_tick(void*, double)
{
    if (session.offline) {
        if (session.first_tick) {
            session.host.log(VISE_LOG_INFO, "2Fast: offline tick received");
            session.first_tick = false;
        }
        return;
    }
    const std::uint64_t online_now = fast::now_ms();
    // Proof of life for the tick itself: when the game freezes, this line
    // either keeps running (the freeze is somewhere else) or stops with the
    // game (the tick is stuck inside a native or a menu call).
    if (session.tick_beat == 0) {
        session.tick_beat = online_now;
    } else if (online_now - session.tick_beat >= 30000) {
        session.tick_beat = online_now;
        const auto& online = session.menu.online;
        session.host.log(VISE_LOG_INFO,
            "2Fast: tick alive signed=" + std::to_string(online.signed_in) +
            " players=" + std::to_string(static_cast<unsigned>(online.count)) +
            " fastermp=" + (online.fastermp ? "1" : "0"));
    }
    const bool has_context = has_script_context();
    if (has_context && session.menu.preferences.online_scan && online_now >= session.online_at) {
        session.online_at = online_now + 1000;
        const vise::game::NativeInvoker game(session.host);
        if (!session.network_safe)
            session.network_safe = fast::online::mark_safe(game);
        fast::online::poll(game, session.menu.online);
        const auto& online = session.menu.online;
        if (!session.online_probe) {
            session.online_probe = true;
            session.host.log(VISE_LOG_INFO,
                "2Fast: online probe signed_online=" + std::to_string(online.diag_signed) +
                " network_safe=" + (session.network_safe ? "1" : "0") +
                " fastermp=" + (online.fastermp ? "1" : "0") +
                " valid_indices=" + std::to_string(online.diag_valid) +
                " pool_peds=" + std::to_string(online.diag_pool) +
                " puppets=" + std::to_string(online.diag_puppets) +
                " players=" + std::to_string(online.count));
        }
        if (online.signed_in != session.online_seen || online.count != session.online_count ||
            online.fastermp != session.online_fastermp) {
            session.online_seen = online.signed_in;
            session.online_count = online.count;
            session.online_fastermp = online.fastermp;
            session.host.log(VISE_LOG_INFO,
                "2Fast: online state signed=" + std::to_string(online.signed_in) +
                " players=" + std::to_string(online.count) +
                " signed_online=" + std::to_string(online.diag_signed) +
                " valid_indices=" + std::to_string(online.diag_valid) +
                " fastermp=" + (online.fastermp ? "1" : "0") +
                " puppets=" + std::to_string(online.diag_puppets));
        }
        if (panel == Panel::visible)
            display = session.menu;
    }
    if (has_context)
        session.aimbot.update(session.host, session.menu.preferences.aim, session.menu.online, online_now);
    if (panel != Panel::closed)
        update_panel();
    if (panel == Panel::closed && session.polling) {
        session.gameplay.cancel(session.host);
        fast::release_gamepad();
        session.polling = false;
        typing = false;
        typed.clear();
    }
    if (has_context) {
        if (const auto spawn = session.spawner.update(session.host, fast::now_ms()); spawn != ToolResult::none) {
            auto& menu = session.menu;
            if (spawn == ToolResult::spawned) {
                menu.preferences.recent.push_front(session.spawner.vehicle());
                session.save_at = fast::now_ms() + 350;
            }
            menu.spawned = session.spawner.vehicle();
            menu.result = spawn;
            menu.progress = 0;
            display = menu;
        } else if (session.menu.result == ToolResult::spawning) {
            session.menu.progress = static_cast<std::uint8_t>(session.spawner.progress());
            display = session.menu;
        }
    }
    if (has_context) {
        if (session.giver.busy()) {
            const auto give = session.giver.update(session.host, fast::now_ms());
            if (give != ToolResult::none) {
                auto& menu = session.menu;
                menu.result = give;
                menu.progress = 0;
                display = menu;
            }
        } else if (session.menu.result == ToolResult::giving) {
            session.menu.progress = static_cast<std::uint8_t>(session.giver.progress());
            display = session.menu;
        }
    }
    if (has_context)
        session.toggles.update(session.host, session.menu.preferences.toggles, fast::now_ms());
    if (auto* updater = session.updater.get()) {
        if (session.menu.preferences.updates)
            updater->start();
        if (const auto status = updater->status(); status.serial != session.menu.update.serial) {
            session.menu.set_update(status);
            display = session.menu;
        }
        fast::update::Log entry;
        while (updater->take_log(entry))
            session.host.log(entry.warning ? VISE_LOG_WARN : VISE_LOG_INFO, entry.text);
    }
    if (fast::preview::Report report; overlay.photo_report(report))
        session.host.log(report.problem ? VISE_LOG_WARN : VISE_LOG_INFO, report.text);
    if (session.save_at && (panel == Panel::closed || fast::now_ms() >= session.save_at))
        save_changes();
}

void stop()
{
    panel = Panel::closed;
    if (vise_handle_valid(session.key))
        session.host.unregister_key(session.key);
    if (vise_handle_valid(session.hud))
        session.host.unregister_hud(session.hud);
    if (vise_handle_valid(session.tick))
        session.host.unregister_tick(session.tick);
    if (session.polling)
        fast::release_gamepad();
    save_changes();
    overlay = {};
    last_frame = 0;
    last_tick = 0;
    session = {};
}

void start_updater(const vise::Host& host, const std::filesystem::path& folder)
{
    const auto running = fast::update::parse_version(FAST_VERSION);
    const auto plugin = fast::update::running_plugin();
    if (!running || plugin.empty() || folder.empty()) {
        host.log(VISE_LOG_WARN, "2Fast: update checks are off, the plugin file could not be found");
        return;
    }
    try {
        fast::update::Environment environment;
        environment.host = {*running, host.get()->abi_major, host.get()->abi_minor, FAST_GAME_BUILD};
        environment.plugin = plugin;
        environment.folder = folder / L"2Fast";
        session.updater = std::make_unique<fast::update::Updater>(
            std::move(environment), fast::update::web_network("2Fast/" FAST_VERSION));
    } catch (...) {
        host.log(VISE_LOG_WARN, "2Fast: update checks are off for this session");
    }
}

vise_status_t start(vise::Host host)
{
    const auto* api = host.get();
    if (!api->unregister_tick || !host.has_capability("script_tick"))
        return VISE_ERR_NOT_SUPPORTED;

    session.offline = !host.has_capability("target_image") && !host.has_overlay_draw() && !host.has_natives();
    if (!session.offline) {
        std::string missing;
        const auto need = [&missing](const char* name, bool ok) {
            if (ok)
                return;
            if (!missing.empty())
                missing += ", ";
            missing += name;
        };
        need("overlay_draw capability", host.has_overlay_draw());
        need("keyboard capability", host.has_keyboard());
        need("natives capability", host.has_natives());
        need("unregister_hud", api->unregister_hud != nullptr);
        need("unregister_key", api->unregister_key != nullptr);
        need("is_menu_open", api->is_menu_open != nullptr);
        need("invoke_native", api->invoke_native != nullptr);
        if (!missing.empty()) {
            const std::string text = "2Fast: live mode missing: " + missing;
            host.log(VISE_LOG_ERROR, text.c_str());
            return VISE_ERR_NOT_SUPPORTED;
        }

        vise_target_image_info_v1 target{};
        if (host.target_image(&target) != VISE_OK || vise::view(target.build) != FAST_GAME_BUILD) {
            host.log(VISE_LOG_ERROR, "2Fast: expected GTA VI build " FAST_GAME_BUILD);
            return VISE_ERR_NOT_SUPPORTED;
        }
    }

    if (auto result = host.register_tick(on_tick, nullptr, &session.tick); result != VISE_OK)
        return result;
    if (!session.offline) {
        session.buttons = fast::menu_buttons();
        std::filesystem::path banner;
        std::filesystem::path folder;
        try {
            folder = fast::settings_path().parent_path();
            if (!folder.empty())
                banner = folder / L"2Fast" / L"banner.png";
        } catch (...) {
            host.log(VISE_LOG_WARN, "2Fast: could not locate banner.png");
        }
        try {
            overlay = fast::Overlay(banner, fast::preview::game_store(folder));
        } catch (...) {
            overlay = fast::Overlay(banner);
            host.log(VISE_LOG_WARN, "2Fast: vehicle photos are off for this session");
        }
        if (auto result = host.register_hud(on_hud, nullptr, &session.hud); result != VISE_OK)
            return result;
        if (auto result = host.register_key(on_key, nullptr, &session.key); result != VISE_OK)
            return result;
        session.menu.preferences = fast::load_preferences();
        session.gameplay.online(&session.menu.online);
        start_updater(host, folder);
    }
    return VISE_OK;
}

}

namespace fast::vise {

// Shared startup used by both the VISE plugin entry and the standalone
// self-host DLL (see src/vise/selfhost.cpp). The self-host builds its own
// vise_host_api_v1 and hands it in here so all menu/gameplay logic is reused.
vise_status_t plugin_init(const vise_host_api_v1* api)
{
    const ::vise::Host host(api);
    if (const auto status = host.check(); status != VISE_OK) {
        if (api && api->size >= sizeof(*api) && api->abi_major == VISE_ABI_MAJOR)
            host.log(VISE_LOG_ERROR, "2Fast: incompatible host, requires ABI " FAST_VISE_ABI);
        return status;
    }
    if (session.host)
        return VISE_ERR_ALREADY_REGISTERED;

    session.host = host;
    if (const auto status = start(host); status != VISE_OK) {
        char message[128];
        std::snprintf(message, sizeof(message), "2Fast: startup failed (%s)", vise_status_name(status));
        host.log(VISE_LOG_ERROR, message);
        stop();
        return status;
    }
    host.log(VISE_LOG_INFO, session.offline
        ? "2Fast: offline host, ABI " FAST_VISE_ABI ", tick only"
        : "2Fast: ready, v" FAST_VERSION ", ABI " FAST_VISE_ABI ", GTA VI " FAST_GAME_BUILD
          ", auto-opening (Insert toggles)");
    if (!session.offline) {
        // Show the menu as soon as injection succeeds. Insert still toggles it.
        auto_open = true;
        panel = Panel::requested;
    }
    return VISE_OK;
}

void plugin_deinit(const vise_host_api_v1* api)
{
    if (!api || session.host.get() != api)
        return;
    stop();
    ::vise::Host(api).log(VISE_LOG_INFO, "2Fast: shutdown");
}

}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api, vise_plugin_info_v1* info)
{
    if (const auto status = fast::vise::plugin_init(api); status != VISE_OK)
        return status;
    return vise::fill_info(info, "2Fast Menu", FAST_VERSION, "Mr2Fast");
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api)
{
    fast::vise::plugin_deinit(api);
}
