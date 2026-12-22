#include "gameplay/vehicle/spawn/spawner.hpp"
#include "gameplay/vehicle/spawn/options.hpp"
#include "../world.hpp"

#include <cmath>

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

using namespace veyron;

test::World world;
bool resolvable = true;

vise_host_api_v1 make_host()
{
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
    api.resolve_native_name = [](void* ctx, vise_str_view_t name, uint64_t* out) {
        if (!resolvable || vise::view(name) != "VISE::_CREATE_VEHICLE")
            return VISE_ERR_NOT_FOUND;
        *out = static_cast<test::World*>(ctx)->create_native;
        return VISE_OK;
    };
    return api;
}

ToolResult settle(Spawner& spawner, vise::Host host, std::uint64_t& now, int ticks = 200)
{
    for (int i = 0; i < ticks; ++i) {
        now += 16;
        if (const auto result = spawner.update(host, now); result != ToolResult::none)
            return result;
    }
    return ToolResult::none;
}

std::uint16_t model(std::string_view name)
{
    const auto index = catalog::find_model(name);
    CHECK(index != catalog::no_vehicle);
    return index;
}

}

int main()
{
    auto api = make_host();
    const vise::Host host(&api);
    const auto banshee = model("banshee");
    const auto akane = model("akane");
    const auto hash = catalog::vehicle(banshee)->hash;
    std::uint64_t now = 0;

    {
        Spawner spawner;
        resolvable = false;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawn_unavailable);
        CHECK(!world.requested);
        resolvable = true;
        CHECK(spawner.request(host, catalog::no_vehicle, default_spawn_options, now) == ToolResult::spawn_failed);
        world.player = {};
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::no_player);
    }

    world = {};
    {
        Spawner spawner;
        world.load_polls = 2;
        world.busy_polls = 1;
        world.find_polls = 1;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(world.requested == hash && spawner.busy() && spawner.progress() == 25);
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned);
        CHECK(world.creates == 2 && spawner.last() == world.spawned && !spawner.busy());
        const auto expected = place_ahead(world.position, world.heading, false);
        CHECK(std::abs(world.created_at.x - expected.position.x) < 0.001f);
        CHECK(std::abs(world.created_at.y - expected.position.y) < 0.001f);
        CHECK(std::abs(world.created_at.z - 31.f) < 0.001f && world.created_heading == world.heading);
        CHECK(world.missions.contains(91) && world.unlocked.contains(91) && world.keyless.contains(91));
        CHECK(world.engines.contains(91) && world.tracker == 0 && world.seat == world.spawned);
        CHECK(!world.released);
        now += Spawner::release_delay;
        CHECK(spawner.update(host, now) == ToolResult::none && world.released == hash);

        world.spawned = {92, 0x9200};
        world.created = false;
        world.tracker = 0x2147F71C;
        CHECK(spawner.request(host, akane, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned);
        CHECK(world.seat.lo == 92 && world.deleted.contains(91) && !world.deleted.contains(92));

        world.spawned = {93, 0x9300};
        world.created = false;
        world.tracker = 0x2147F71C;
        const auto keep = bit(SpawnOption::delete_previous);
        CHECK(spawner.request(host, banshee, keep, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned);
        CHECK(world.seat.lo == 92 && !world.deleted.contains(92) && world.tracker == 0x2147F71C);
        CHECK(!world.unlocked.contains(93) && !world.engines.contains(93) && world.missions.contains(93));
    }

    world = {};
    {
        Spawner spawner;
        world.parked = {77, 0x7700};
        world.cars.insert(77);
        world.find_polls = 3;
        CHECK(spawner.request(host, banshee, 0, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned);
        CHECK(spawner.last() == world.spawned && !world.missions.contains(77));
    }

    world = {};
    {
        Spawner spawner;
        world.find_polls = 100000;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now, 400) == ToolResult::lost_track && world.released == hash);

        world = {};
        world.load_polls = 100000;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now, 400) == ToolResult::model_timeout && world.released == hash);

        world = {};
        world.create_result = -1;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawn_failed && world.released == hash);

        world = {};
        world.busy_polls = 100000;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now, 400) == ToolResult::spawn_failed && !world.created);

        world = {};
        world.load_polls = 3;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(spawner.update(host, now + 1) == ToolResult::none);
        CHECK(spawner.request(host, akane, default_spawn_options, now) == ToolResult::spawning);
        CHECK(world.released == hash && world.requested == catalog::vehicle(akane)->hash);
        CHECK(settle(spawner, host, now) == ToolResult::spawned && spawner.vehicle() == akane);

        world = {};
        world.warp_takes = false;
        CHECK(spawner.request(host, banshee, default_spawn_options, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned && !world.seat.valid());

        world = {};
        world.in_vehicle = true;
        CHECK(spawner.request(host, banshee, 0, now) == ToolResult::spawning);
        CHECK(settle(spawner, host, now) == ToolResult::spawned);
        const auto ahead = place_ahead(world.position, world.heading, true);
        CHECK(std::abs(world.created_at.x - ahead.position.x) < 0.001f);
    }
    std::puts("spawn tests passed");
}
