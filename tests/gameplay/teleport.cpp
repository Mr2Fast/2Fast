#include "gameplay/tools.hpp"
#include "gameplay/travel/landmarks.hpp"
#include "world.hpp"

#include <cmath>
#include <cstddef>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

static bool near(vise::Vec3 a, vise::Vec3 b)
{
    return std::abs(a.x - b.x) < 0.01f && std::abs(a.y - b.y) < 0.01f && std::abs(a.z - b.z) < 0.01f;
}

int main()
{
    using namespace fast;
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
    const vise::Host host(&api);

    Gameplay gameplay;
    CHECK(gameplay.run(host, Tool::undo_teleport, 0, 0) == ToolResult::no_undo);
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::no_waypoint);
    world.waypoint = true;
    world.waypoint_at = {100, 200, 0};
    world.mission = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::in_mission);
    world.mission = false;
    world.switching = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::unavailable);
    world.switching = false;
    CHECK(world.frozen.empty() && !world.focused && !world.moves);

    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::checking);
    CHECK(gameplay.pending() && world.frozen.contains(world.player.lo) && world.focused && world.scene_active);
    CHECK(gameplay.run(host, Tool::location, 0, 10) == ToolResult::checking);
    CHECK(gameplay.update(host, 100) == ToolResult::checking && !world.moves);
    world.ground = 12.f;
    CHECK(gameplay.update(host, 500) == ToolResult::checking && !world.moves);
    world.scene_loaded = true;
    world.collision = false;
    CHECK(gameplay.update(host, 600) == ToolResult::checking && world.moves == 1);
    CHECK(near(world.position, {100, 200, 12.6f}) && world.heading == 1.5f);
    CHECK(world.frozen.contains(world.player.lo) && gameplay.progress() == 95);
    CHECK(gameplay.update(host, 700) == ToolResult::checking);
    world.collision = true;
    CHECK(gameplay.update(host, 800) == ToolResult::teleported && !gameplay.pending());
    CHECK(world.frozen.empty() && !world.focused && !world.scene_active && !world.flips);

    world.heading = 0.25f;
    CHECK(gameplay.run(host, Tool::undo_teleport, 0, 1000) == ToolResult::checking);
    CHECK(gameplay.update(host, 1100) == ToolResult::checking);
    CHECK(near(world.position, {10, 20, 30}) && world.heading == 1.5f);
    CHECK(gameplay.update(host, 1200) == ToolResult::teleported);
    CHECK(gameplay.run(host, Tool::undo_teleport, 0, 1300) == ToolResult::checking);
    CHECK(gameplay.update(host, 1400) == ToolResult::checking);
    CHECK(gameplay.update(host, 1500) == ToolResult::teleported);
    CHECK(near(world.position, {100, 200, 12.6f}) && world.heading == 0.25f);

    world = {};
    gameplay = {};
    world.waypoint = true;
    world.waypoint_at = {5, 6, 0};
    world.ground = -30.f;
    world.water = 1.5f;
    world.scene_loaded = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::checking);
    CHECK(gameplay.update(host, 10) == ToolResult::checking);
    CHECK(near(world.position, {5, 6, 2.1f}));
    CHECK(gameplay.update(host, 20) == ToolResult::teleported);

    world = {};
    gameplay = {};
    world.in_vehicle = true;
    world.waypoint = true;
    world.ground = 3.f;
    world.scene_loaded = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::checking);
    CHECK(world.frozen.contains(world.vehicle.lo) && !world.frozen.contains(world.player.lo));
    CHECK(gameplay.update(host, 10) == ToolResult::checking && near(world.position, {0, 0, 4}));
    CHECK(gameplay.update(host, 20) == ToolResult::teleported && world.flips == 1 && world.frozen.empty());

    world = {};
    gameplay = {};
    world.in_vehicle = true;
    world.waypoint = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::checking);
    world.exists = false;
    CHECK(gameplay.update(host, 10) == ToolResult::no_player && !gameplay.pending());
    CHECK(!world.focused && !world.scene_active && !world.moves);
    CHECK(gameplay.run(host, Tool::undo_teleport, 0, 20) == ToolResult::no_undo);

    world = {};
    gameplay = {};
    int downtown = -1;
    for (std::size_t i = 0; i < landmarks.size(); ++i)
        if (landmarks[i].name == "Downtown Tower")
            downtown = static_cast<int>(i);
    CHECK(downtown >= 0);
    CHECK(gameplay.run(host, Tool::location, static_cast<int>(landmarks.size()), 0) == ToolResult::unavailable);
    CHECK(gameplay.run(host, Tool::location, downtown, 0) == ToolResult::checking);
    CHECK(gameplay.update(host, 7999) == ToolResult::checking && gameplay.progress() == 89);
    CHECK(gameplay.update(host, 8000) == ToolResult::checking);
    CHECK(near(world.position, {-16.9f, -905.f, 185.f}));
    CHECK(gameplay.update(host, 8100) == ToolResult::teleported);

    world = {};
    gameplay = {};
    world.waypoint = true;
    CHECK(gameplay.run(host, Tool::waypoint, 0, 0) == ToolResult::checking);
    CHECK(gameplay.update(host, 8000) == ToolResult::no_ground);
    CHECK(!world.moves && world.frozen.empty() && !world.focused && !world.scene_active);
    CHECK(gameplay.run(host, Tool::undo_teleport, 0, 9000) == ToolResult::no_undo);

    CHECK(gameplay.run(host, Tool::waypoint, 0, 10000) == ToolResult::checking);
    gameplay.cancel(host);
    CHECK(!gameplay.pending() && world.frozen.empty() && !world.focused && !world.moves);
    const int calls = world.calls;
    gameplay.cancel(host);
    CHECK(world.calls == calls);
}
