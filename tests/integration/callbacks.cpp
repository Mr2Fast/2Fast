#include "gameplay/vehicle/catalog/vehicles.hpp"
#include "input/gamepad.hpp"
#include "platform/platform.hpp"
#include "vise/controls.hpp"
#include "../gameplay/world.hpp"

#include <vise_game.hpp>
#include <vise_natives.hpp>
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <string_view>

VISE_PLUGIN_ENTRY(const vise_host_api_v1*, vise_plugin_info_v1*);
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*);

namespace {

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

bool foreground = true;
std::uint64_t clock_ms = 1000;
bool menu_open = false;
bool in_tick = false;
std::string_view missing;
std::string_view build = "1.0.2.1";
vise_tick_fn tick{};
vise_key_fn key{};
vise_hud_fn hud{};
int rectangles = 0;
int labels = 0;
fast::Gamepad pad;
int polls = 0;
bool reading_controller = false;
std::string screen;
std::filesystem::path preferences;
test::World world;
std::set<std::uint32_t> disabled[3];
bool fail_controls = false;
bool bridge_available = true;
bool pad_blocked = false;
std::set<int> blocked_keys;
std::set<int> extra_keys;
std::uint32_t expected_flags = VH_BLOCK_PAD_NAV;

vise_host_api_v1 make_host()
{
    vise_host_api_v1 host{};
    host.size = sizeof(host);
    host.abi_major = VISE_ABI_MAJOR;
    host.abi_minor = VISE_ABI_MINOR;
    host.query_capability = [](void*, vise_str_view_t name, int32_t* present) {
        *present = vise::view(name) != missing;
        return VISE_OK;
    };
    host.target_image = [](void*, vise_target_image_info_v1* target) {
        target->build = vise::view(build);
        return VISE_OK;
    };
    host.resolve_native_name = [](void*, vise_str_view_t name, uint64_t* out) {
        if (vise::view(name) != "VISE::_CREATE_VEHICLE")
            return VISE_ERR_NOT_FOUND;
        *out = world.create_native;
        return VISE_OK;
    };
    host.is_menu_open = [](void*, int32_t* open) {
        *open = menu_open;
        return VISE_OK;
    };
    host.invoke_native = [](void*, uint64_t hash, vise_native_ctx_v1* call) {
        CHECK(in_tick);
        if (hash == vise::natives::PAD::DISABLE_CONTROL_ACTION) {
            CHECK(call->arg_count == 3 && call->args[2] == 1);
            const auto group = call->args[0];
            CHECK(group == 0 || group == 2);
            CHECK(disabled[group].insert(static_cast<std::uint32_t>(call->args[1])).second);
            return fail_controls ? VISE_ERR_UNAVAILABLE : VISE_OK;
        }
        return world.invoke(hash, *call);
    };
    host.register_tick = [](void*, vise_tick_fn fn, void*, vise_handle_t* handle) {
        tick = fn;
        *handle = {1, 1};
        return VISE_OK;
    };
    host.register_hud = [](void*, vise_hud_fn fn, void*, vise_handle_t* handle) {
        hud = fn;
        *handle = {2, 1};
        return VISE_OK;
    };
    host.register_key = [](void*, vise_key_fn fn, void*, vise_handle_t* handle) {
        key = fn;
        *handle = {3, 1};
        return VISE_OK;
    };
    host.unregister_tick = [](void*, vise_handle_t handle) {
        CHECK(tick && handle.id == 1);
        tick = nullptr;
        return VISE_OK;
    };
    host.unregister_hud = [](void*, vise_handle_t handle) {
        CHECK(hud && handle.id == 2);
        hud = nullptr;
        return VISE_OK;
    };
    host.unregister_key = [](void*, vise_handle_t handle) {
        CHECK(key && handle.id == 3);
        key = nullptr;
        return VISE_OK;
    };
    return host;
}

std::string read_settings()
{
    std::ifstream file(preferences);
    return {std::istreambuf_iterator<char>(file), {}};
}

void render(bool visible)
{
    vise_draw_api_v1 draw{};
    draw.size = sizeof(draw);
    draw.viewport_width = 1920;
    draw.viewport_height = 1080;
    draw.draw_line = [](void*, float, float, float, float, float, float, float, float, float) {};
    draw.draw_rect = [](void*, float x, float y, float w, float h, float, float, float, float, float) {
        CHECK(x >= 0 && y > 115 && x + w < 550 && y + h < 960);
        ++rectangles;
    };
    draw.draw_text_px = [](void*, float, float, vise_str_view_t text, float, int32_t,
                           float, float, float, float, int32_t) {
        CHECK(!vise::view(text).empty());
        screen.append(vise::view(text));
        screen += '\n';
        ++labels;
    };
    rectangles = labels = 0;
    screen.clear();
    hud(nullptr, &draw);
    CHECK(visible ? rectangles > 0 && labels > 0 : rectangles == 0 && labels == 0);
}

void step(bool visible)
{
    const auto previous_polls = polls;
    pad_blocked = false;
    blocked_keys.clear();
    for (auto& actions : disabled)
        actions.clear();
    in_tick = true;
    tick(nullptr, 1.0 / 60.0);
    in_tick = false;
    const bool captured = bridge_available && polls != previous_polls;
    CHECK(pad_blocked == captured);
    if (captured) {
        std::set<int> menu_keys{VK_INSERT, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK};
        menu_keys.insert(extra_keys.begin(), extra_keys.end());
        CHECK(blocked_keys == menu_keys);
    } else {
        CHECK(blocked_keys.empty());
    }
    if (polls == previous_polls) {
        CHECK(!visible && disabled[0].empty() && disabled[2].empty());
    } else if (fail_controls) {
        CHECK(disabled[0].size() == 1 && disabled[2].empty());
    } else {
        CHECK(disabled[0] == disabled[2]);
        for (auto name : {"INPUT_PHONE", "INPUT_HUD_SPECIAL", "INPUT_VEH_RADIO_WHEEL",
                          "INPUT_DETONATE", "INPUT_JUMP", "INPUT_DUCK", "INPUT_VEH_HANDBRAKE",
                          "INPUT_GAME_MENU_UP", "INPUT_GAME_MENU_DOWN", "INPUT_GAME_MENU_LEFT",
                          "INPUT_GAME_MENU_RIGHT", "INPUT_GAME_MENU_ACCEPT", "INPUT_GAME_MENU_CANCEL"})
            CHECK(disabled[0].contains(vise::game::joaat32(name)));
        for (auto name : {"INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_LOOK_LR", "INPUT_LOOK_UD",
                          "INPUT_SPRINT", "INPUT_ATTACK", "INPUT_AIM", "INPUT_VEH_MOVE_LR",
                          "INPUT_VEH_ACCELERATE", "INPUT_VEH_BRAKE", "INPUT_VEH_EXIT", "INPUT_COVER"})
            CHECK(!disabled[0].contains(vise::game::joaat32(name)));
    }
    render(visible);
}

void toggle()
{
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0);
}

void press(unsigned vk)
{
    key(nullptr, vk, 1, 0);
    key(nullptr, vk, 0, 0);
    step(true);
}

void test_tools()
{
    toggle();
    step(true);
    CHECK(screen.find("Player") != std::string::npos && world.calls == 0);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("Repair vehicle") != std::string::npos && world.calls == 0);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("Enter a vehicle") != std::string::npos && !world.repairs);
    world.in_vehicle = true;
    world.exists = false;
    press(VK_RETURN);
    CHECK(!world.repairs);
    world.exists = true;
    press(VK_RETURN);
    CHECK(screen.find("Vehicle repaired") != std::string::npos);
    key(nullptr, VK_RETURN, 1, VISE_KEY_MOD_REPEAT);
    step(true);
    CHECK(world.repairs == 1 && world.tyres == 255 && world.health == 3);
    press(VK_BACK);
    CHECK(screen.find("2  /  12") != std::string::npos);
    press(VK_UP);
    press(VK_RETURN);
    CHECK(screen.find("Vehicle repaired") == std::string::npos);
    world.mission = true;
    press(VK_RETURN);
    CHECK(screen.find("Free roam only") != std::string::npos && !world.clears);
    world.mission = false;
    world.alive = false;
    press(VK_RETURN);
    CHECK(screen.find("Player unavailable") != std::string::npos && !world.clears);
    world.alive = true;
    world.failure = vise::natives::PLAYER::CLEAR_PLAYER_WANTED_LEVEL;
    press(VK_RETURN);
    CHECK(screen.find("Unavailable") != std::string::npos && !world.clears);
    world.failure = 0;
    press(VK_RETURN);
    CHECK(screen.find("Checking heat") != std::string::npos && world.wanted == 0);
    clock_ms += 500;
    step(true);
    CHECK(screen.find("Heat clear unavailable") != std::string::npos);
    press(VK_RETURN);
    CHECK(screen.find("Checking heat") != std::string::npos && world.clears == 1);
    press(VK_BACK);
    const int calls = world.calls;
    clock_ms += 500;
    step(true);
    CHECK(world.calls == calls);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_RETURN);
    if (screen.find("12:00") == std::string::npos)
        std::fprintf(stderr, "LANDING SCREEN:\n%s\n", screen.c_str());
    CHECK(screen.find("12:00") != std::string::npos);
    for (int i = 0; i < 12; ++i)
        press(VK_RIGHT);
    CHECK(screen.find("00:00") != std::string::npos && !world.changes);
    pad = {5, fast::Prompts::playstation};
    step(true);
    pad.x = -32767;
    step(true);
    CHECK(screen.find("23:00") != std::string::npos && !world.changes);
    pad.x = 0;
    pad.select = true;
    step(true);
    step(true);
    CHECK(screen.find("Time set") != std::string::npos && world.changes == 1 && world.hour == 23);
    pad = {};
    step(true);
    press(VK_RIGHT);
    CHECK(screen.find("Time set") == std::string::npos && world.changes == 1);
    world.apply = false;
    press(VK_RETURN);
    CHECK(screen.find("Could not confirm") != std::string::npos);
    world.apply = true;
    press(VK_BACK);
    CHECK(screen.find("5  /  12") != std::string::npos);
    press(VK_UP);
    press(VK_UP);
    press(VK_UP);
    press(VK_UP);
    press(VK_RETURN);
    press(VK_DOWN);
    CHECK(screen.find("God mode") != std::string::npos && screen.find("TURN ON") != std::string::npos);
    press(VK_RETURN);
    CHECK(screen.find("TURN OFF") != std::string::npos);
    CHECK(world.invincible.contains(world.player.lo) && world.player_god);
    toggle();
    step(false);
    CHECK(read_settings().find("remember_toggles=1\ntoggles=god_mode\n") != std::string::npos);
    world.invincible.clear();
    clock_ms += 300;
    step(false);
    CHECK(world.invincible.contains(world.player.lo));
    toggle();
    step(true);
    press(VK_RETURN);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("TURN ON") != std::string::npos && world.invincible.empty() && !world.player_god);
    toggle();
    step(false);
    CHECK(read_settings().find("toggles=\n") != std::string::npos);
}

void wait_for(std::string_view text)
{
    for (int i = 0; i < 40 && screen.find(text) == std::string::npos; ++i) {
        clock_ms += 16;
        step(true);
    }
    CHECK(screen.find(text) != std::string::npos);
}

void test_spawning()
{
    world = {};
    toggle();
    step(true);
    press(VK_DOWN);
    press(VK_RETURN);
    press(VK_RETURN);
    CHECK(screen.find("Browse by class") != std::string::npos && screen.find("Spawn options") != std::string::npos);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("Super") != std::string::npos && screen.find("BROWSE BY CLASS") != std::string::npos);
    press(VK_RETURN);
    CHECK(screen.find("Progen Emerus") != std::string::npos);
    CHECK(screen.find("VEHICLE") != std::string::npos && screen.find("PIN") != std::string::npos);
    extra_keys = {'F'};
    press('F');
    CHECK(screen.find("Pinned to favorites") != std::string::npos);
    press(VK_RETURN);
    CHECK(world.requested == fast::catalog::vehicle(0)->hash);
    wait_for("Spawned Progen Emerus");
    CHECK(world.seat == world.spawned && world.tracker == 0 && world.engines.contains(91));
    press(VK_BACK);
    extra_keys.clear();
    press(VK_BACK);
    press(VK_UP);
    press(VK_UP);
    press(VK_UP);
    press(VK_RETURN);
    CHECK(screen.find("Type a car name") != std::string::npos);
    expected_flags = VH_BLOCK_PAD_NAV | VH_BLOCK_KEYBOARD;
    for (int vk = '0'; vk <= 'Z'; ++vk) {
        if (vk <= '9' || vk >= 'A')
            extra_keys.insert(vk);
    }
    extra_keys.insert({VK_SPACE, VK_OEM_7, VK_OEM_MINUS});
    for (const char letter : std::string_view("BANSHEE"))
        key(nullptr, letter, 1, 0);
    step(true);
    CHECK(screen.find("banshee") != std::string::npos && screen.find("Bravado Banshee") != std::string::npos);
    CHECK(screen.find("ERASE") != std::string::npos);
    world.spawned = {92, 0x9200};
    world.created = false;
    world.tracker = 0x2147F71C;
    press(VK_RETURN);
    wait_for("Spawned Bravado Banshee");
    CHECK(world.seat.lo == 92 && world.deleted.contains(91));
    toggle();
    step(false);
    expected_flags = VH_BLOCK_PAD_NAV;
    extra_keys.clear();
    const auto saved = read_settings();
    CHECK(saved.find("spawn_options=warp_in,delete_previous,ready,remove_tracker\n") != std::string::npos);
    CHECK(saved.find("favorites=emerus\nrecent=banshee,emerus\n") != std::string::npos);
}

}

namespace fast {
MenuButtons menu_buttons() noexcept
{
    if (!bridge_available)
        return {};
    return {
        [](std::uint32_t flags) {
            CHECK(in_tick && flags == expected_flags && !pad_blocked);
            pad_blocked = true;
        },
        [](int vk) { CHECK(in_tick && blocked_keys.insert(vk).second); }
    };
}
std::filesystem::path settings_path() { return preferences; }
bool focused() noexcept { return foreground; }
std::uint64_t now_ms() noexcept { return clock_ms; }
Gamepad read_gamepad() noexcept
{
    CHECK(in_tick);
    reading_controller = true;
    ++polls;
    return pad;
}
void release_gamepad() noexcept
{
    reading_controller = false;
}
}

int main()
{
    const auto directory = std::filesystem::temp_directory_path() /
        ("2Fast-test-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    CHECK(std::filesystem::create_directory(directory));
    preferences = directory / "2Fast.ini";
    auto host = make_host();
    vise_plugin_info_v1 info{};
    --host.abi_minor;
    CHECK(vise_plugin_init(&host, &info) == VISE_ERR_ABI_MISMATCH);
    ++host.abi_minor;
    for (auto capability : {"keyboard", "overlay_draw", "script_tick", "natives"}) {
        missing = capability;
        CHECK(vise_plugin_init(&host, &info) == VISE_ERR_NOT_SUPPORTED);
    }
    missing = {};
    build = "unknown";
    CHECK(vise_plugin_init(&host, &info) == VISE_ERR_NOT_SUPPORTED);
    build = "1.0.2.1";
    host.register_key = nullptr;
    CHECK(vise_plugin_init(&host, &info) == VISE_ERR_NOT_SUPPORTED);
    CHECK(!tick && !hud && !key);

    host = make_host();
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    CHECK(vise::view(info.name) == "2Fast Menu" && tick && hud && key);
    CHECK(vise_plugin_init(&host, &info) == VISE_ERR_ALREADY_REGISTERED);
    pad = {1, fast::Prompts::xbox, 0, 0, true, true};
    step(false);
    CHECK(polls == 0);
    pad = {};
    hud(nullptr, nullptr);
    toggle();
    step(false);
    key(nullptr, VK_F4, 1, 0);
    key(nullptr, VK_F5, 1, 0);
    key(nullptr, VK_INSERT, 1, VISE_KEY_MOD_ALT);
    step(false);
    key(nullptr, VK_INSERT, 1, VISE_KEY_MOD_SHIFT);
    render(false);
    step(true);
    key(nullptr, VK_INSERT, 1, VISE_KEY_MOD_REPEAT);
    key(nullptr, VK_INSERT, 0, 0);
    step(true);
    toggle();
    step(false);
    CHECK(!reading_controller);

    pad = {1, fast::Prompts::playstation};
    toggle();
    step(true);
    pad.y = -32767;
    step(true);
    CHECK(screen.find("12  /  12") != std::string::npos);
    step(true);
    pad = {};
    fail_controls = true;
    press(VK_DOWN);
    CHECK(screen.find("1  /  12") != std::string::npos);
    fail_controls = false;
    step(true);
    toggle();
    step(false);

    toggle();
    step(true);
    menu_open = true;
    step(false);
    CHECK(!reading_controller);
    toggle();
    step(false);
    menu_open = false;
    step(false);

    toggle();
    step(true);
    foreground = false;
    render(false);
    foreground = true;
    step(false);
    toggle();
    step(true);
    foreground = false;
    step(false);
    foreground = true;
    step(false);

    toggle();
    step(true);
    clock_ms += 1000;
    step(false);
    toggle();
    step(true);
    clock_ms += 300;
    render(true);
    clock_ms += 300;
    render(false);
    step(false);
    toggle();
    step(true);
    hud(nullptr, nullptr);
    step(false);

    pad = {1, fast::Prompts::xbox, 0, 0, true};
    toggle();
    step(true);
    CHECK(screen.find("Teleport") != std::string::npos && screen.find("Vehicle") != std::string::npos);
    CHECK(screen.find("A\n") != std::string::npos);
    step(true);
    CHECK(screen.find("Teleport") != std::string::npos);
    pad.select = false;
    for (int i = 0; i < 9; ++i) {
        pad.y = 32767;
        step(true);
        pad.y = 0;
        step(true);
    }
    pad.select = true;
    step(true);
    step(true);
    CHECK(screen.find("UI scale") != std::string::npos && screen.find("100%") != std::string::npos);
    pad.select = false;
    pad.x = 9000;
    step(true);
    CHECK(screen.find("100%") != std::string::npos);
    pad.x = 23000;
    step(true);
    CHECK(screen.find("105%") != std::string::npos);
    clock_ms += 300;
    step(true);
    CHECK(screen.find("105%") != std::string::npos);
    clock_ms += 60;
    pad.x = 12000;
    step(true);
    CHECK(screen.find("110%") != std::string::npos);
    pad.x = 0;
    pad.y = 32767;
    step(true);
    CHECK(screen.find("95%") != std::string::npos);
    pad.y = 0;
    pad.x = -32767;
    step(true);
    CHECK(screen.find("90%") != std::string::npos);
    pad = {};
    step(true);
    CHECK(screen.find("Backspace") != std::string::npos);
    pad = {2, fast::Prompts::playstation, 0, 0, false, true};
    step(true);
    CHECK(screen.find("BACK") != std::string::npos && screen.find("Backspace") == std::string::npos);
    pad.back = false;
    step(true);
    key(nullptr, VK_DOWN, 1, 0);
    step(true);
    key(nullptr, VK_DOWN, 1, 0);
    step(true);
    CHECK(screen.find("Vehicle photos") != std::string::npos && screen.find("TURN ON") != std::string::npos);
    key(nullptr, VK_DOWN, 1, 0);
    step(true);
    CHECK(screen.find("Check for updates") != std::string::npos && screen.find("TURN ON") != std::string::npos);
    key(nullptr, VK_DOWN, 1, 0);
    step(true);
    CHECK(screen.find("Online players") != std::string::npos);
    key(nullptr, VK_DOWN, 1, 0);
    step(true);
    CHECK(screen.find("Enter") != std::string::npos && screen.find("RESTORE") != std::string::npos);
    pad.select = true;
    step(true);
    pad.select = false;
    step(true);
    for (int i = 0; i < 5; ++i) {
        key(nullptr, VK_UP, 1, 0);
        step(true);
    }
    CHECK(screen.find("100%") != std::string::npos && screen.find("95%") != std::string::npos);
    pad.back = true;
    step(true);
    step(true);
    CHECK(screen.find("Settings") != std::string::npos);
    pad.back = false;
    step(true);
    pad.back = true;
    step(false);
    step(false);
    pad = {3, fast::Prompts::nintendo};
    toggle();
    step(true);
    CHECK(screen.find("B\n") != std::string::npos);
    pad.y = -32767;
    step(true);
    pad.y = 0;
    pad.select = true;
    step(false);
    step(false);

    pad = {1, fast::Prompts::xbox, 0, 32767};
    toggle();
    step(true);
    clock_ms += 400;
    step(true);
    CHECK(screen.find("1  /  12") != std::string::npos);
    pad.y = 0;
    step(true);
    for (int i = 0; i < 9; ++i) {
        pad.y = 32767;
        step(true);
        pad.y = 0;
        step(true);
    }
    pad.select = true;
    step(true);
    CHECK(screen.find("UI scale") != std::string::npos);
    pad.select = false;
    pad.back = true;
    step(true);
    CHECK(screen.find("Settings") != std::string::npos);
    pad.back = false;
    step(true);
    pad.back = true;
    step(false);
    step(false);

    pad = {};
    test_tools();
    test_spawning();
    toggle();
    step(true);
    press(VK_UP);
    press(VK_UP);
    press(VK_RETURN);
    CHECK(screen.find("Move up") != std::string::npos);
    CHECK(screen.find("Open menu") != std::string::npos);
    press(VK_UP);
    CHECK(screen.find("8  /  8") != std::string::npos);
    CHECK(screen.find("Pin vehicle") != std::string::npos);
    press(VK_BACK);
    press(VK_RETURN);
    CHECK(screen.find("Move up") != std::string::npos);
    press(VK_BACK);
    press(VK_UP);
    press(VK_RETURN);
    press(VK_RIGHT);
    press(VK_DOWN);
    press(VK_LEFT);
    toggle();
    step(false);
    CHECK(std::filesystem::exists(preferences));
    vise_plugin_shutdown(&host);
    CHECK(!reading_controller);
    CHECK(!tick && !key && !hud);
    bridge_available = false;
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    toggle();
    step(true);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("105%") != std::string::npos && screen.find("90%") != std::string::npos);
    press(VK_UP);
    press(VK_RETURN);
    press(VK_DOWN);
    CHECK(screen.find("100%") != std::string::npos && screen.find("95%") != std::string::npos);
    vise_plugin_shutdown(&host);
    std::ifstream saved(preferences);
    const std::string content{std::istreambuf_iterator<char>(saved), {}};
    CHECK(content.find("scale=100") != std::string::npos && content.find("opacity=95") != std::string::npos);
    saved.close();
    std::ofstream(preferences) << "[2Fast]\nscale=120\nopacity=invalid\n";
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    toggle();
    step(true);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("100%") != std::string::npos && screen.find("95%") != std::string::npos);
    const auto locked = CreateFileW(preferences.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(locked != INVALID_HANDLE_VALUE);
    press(VK_RIGHT);
    clock_ms += 360;
    step(true);
    CHECK(screen.find("Save failed") != std::string::npos);
    CHECK(screen.find("105%") != std::string::npos);
    CHECK(CloseHandle(locked));
    press(VK_RIGHT);
    clock_ms += 360;
    step(true);
    CHECK(screen.find("Save failed") == std::string::npos);
    CHECK(screen.find("110%") != std::string::npos);
    vise_plugin_shutdown(&host);
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    toggle();
    step(true);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_DOWN);
    press(VK_RETURN);
    CHECK(screen.find("110%") != std::string::npos);
    vise_plugin_shutdown(&host);

    world = {};
    std::ofstream(preferences) << "[2Fast]\nscale=100\nopacity=95\nremember_toggles=1\ntoggles=god_mode,infinite_stamina\n";
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    CHECK(world.invincible.contains(world.player.lo) && world.stamina.contains(world.player.lo));
    toggle();
    step(true);
    for (int i = 0; i < 9; ++i)
        press(VK_DOWN);
    press(VK_RETURN);
    press(VK_DOWN);
    press(VK_DOWN);
    CHECK(screen.find("Remember toggles") != std::string::npos && screen.find("TURN OFF") != std::string::npos);
    press(VK_RETURN);
    CHECK(screen.find("TURN ON") != std::string::npos);
    toggle();
    step(false);
    CHECK(read_settings().find("remember_toggles=0\ntoggles=\n") != std::string::npos);
    CHECK(world.invincible.contains(world.player.lo));
    vise_plugin_shutdown(&host);
    world = {};
    std::ofstream(preferences) << "[2Fast]\nscale=100\nopacity=95\nremember_toggles=0\ntoggles=god_mode\n";
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    clock_ms += 300;
    step(false);
    CHECK(world.invincible.empty() && world.calls == 0);
    vise_plugin_shutdown(&host);
    std::ofstream(preferences) << "[2Fast]\nscale=100\nopacity=95\nremember_toggles=1\ntoggles=god_mode,bogus\n";
    CHECK(vise_plugin_init(&host, &info) == VISE_OK);
    key(nullptr, VK_INSERT, 1, 0);
    key(nullptr, VK_INSERT, 0, 0); // cancel auto-open; the suite drives the menu from Insert
    step(false);
    CHECK(world.invincible.empty() && world.calls == 0);
    vise_plugin_shutdown(&host);
    CHECK(std::filesystem::remove(preferences));
    CHECK(std::filesystem::remove(directory));
    CHECK(!tick && !key && !hud);
}
