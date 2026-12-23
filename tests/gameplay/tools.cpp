#include "gameplay/tools.hpp"
#include "world.hpp"

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

int main()
{
    using namespace fast;
    using namespace vise::natives;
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
    for (const auto tool : {Tool::repair, Tool::clear_wanted, Tool::set_time, Tool::heal}) {
        world = {};
        world.in_vehicle = true;
        world.failure = vise::story::mission_active_hash;
        CHECK(gameplay.run(host, tool, 12, 0) == ToolResult::unavailable);
        world.failure = 0;
        world.mission = true;
        CHECK(gameplay.run(host, tool, 12, 0) == ToolResult::in_mission);
        world.mission = false;
        world.empty = ENTITY::IS_ENTITY_DEAD;
        CHECK(gameplay.run(host, tool, 12, 0) == ToolResult::no_player);
        world.empty = 0;
        world.player = {};
        CHECK(gameplay.run(host, tool, 12, 0) == ToolResult::no_player);
        CHECK(!world.repairs && !world.clears && !world.changes && !world.healed && !world.armour);
    }

    world = {};
    world.in_vehicle = true;
    world.failure = VEHICLE::SET_VEHICLE_FIXED;
    CHECK(gameplay.run(host, Tool::repair, 0, 0) == ToolResult::unavailable);
    CHECK(!world.health && !world.tyres);
    world.failure = VEHICLE::SET_VEHICLE_TYRE_FIXED;
    CHECK(gameplay.run(host, Tool::repair, 0, 0) == ToolResult::incomplete);
    world.failure = 0;
    world.apply = false;
    CHECK(gameplay.run(host, Tool::repair, 0, 0) == ToolResult::unconfirmed);
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking);
    CHECK(gameplay.update(host, 499) == ToolResult::checking && world.clears == 1);
    CHECK(gameplay.update(host, 500) == ToolResult::checking && world.clears == 2);
    CHECK(gameplay.update(host, 1000) == ToolResult::unconfirmed && !gameplay.pending());
    world.empty = PLAYER::GET_PLAYER_WANTED_LEVEL;
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::unavailable);
    world.empty = 0;
    world.wanted = 7;
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::unavailable);
    CHECK(world.clears == 2);
    world.wanted = 0;
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking);
    world.mission = true;
    CHECK(gameplay.update(host, 500) == ToolResult::in_mission && !gameplay.pending());
    world.mission = false;
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking);
    ++world.player.lo;
    CHECK(gameplay.update(host, 500) == ToolResult::no_player && !gameplay.pending());
    CHECK(gameplay.run(host, Tool::clear_wanted, 0, 0) == ToolResult::checking);
    CHECK(gameplay.update(host, 4000) == ToolResult::timed_out && !gameplay.pending());

    world = {};
    CHECK(gameplay.run(host, Tool::set_time, -1, 0) == ToolResult::unavailable);
    CHECK(gameplay.run(host, Tool::set_time, 24, 0) == ToolResult::unavailable);
    CHECK(!world.changes);
    world.empty = CLOCK::GET_CLOCK_HOURS;
    CHECK(gameplay.run(host, Tool::set_time, 0, 0) == ToolResult::unconfirmed);
    world.empty = 0;
    CHECK(gameplay.run(host, Tool::set_time, 0, 0) == ToolResult::time_set);
    CHECK(world.hour == 0 && world.minute == 0);

    world = {};
    CHECK(gameplay.run(host, Tool::heal, 0, 0) == ToolResult::healed);
    CHECK(world.healed == 1 && world.armour == 6);
    world.max_health = 0;
    CHECK(gameplay.run(host, Tool::heal, 0, 0) == ToolResult::healed);
    CHECK(world.healed == 2 && world.armour == 12);
    world.failure = ENTITY::SET_ENTITY_HEALTH;
    CHECK(gameplay.run(host, Tool::heal, 0, 0) == ToolResult::unavailable);
    world.failure = PED::_FORCE_SET_PED_ARMOUR_ON_BODY_PART;
    CHECK(gameplay.run(host, Tool::heal, 0, 0) == ToolResult::incomplete);
    world.failure = 0;

    // FasterMP stand-ins have no official slot: the live snapshot must resolve
    // the target, and the slot lookup must stay as the fallback. Break the slot
    // lookup on purpose so the two paths cannot be confused.
    world = {};
    world.empty = PLAYER::GET_PLAYER_PED;
    world.peds.insert(55);
    online::State state;
    state.checked = true;
    state.count = 1;
    state.puppets[0] = true;
    state.peds[0] = vise::NativeHandle{55, 0x5500};
    gameplay.online(&state);
    CHECK(gameplay.run(host, Tool::teleport_player, 0, 0) == ToolResult::checking);
    CHECK(gameplay.pending());
    gameplay.cancel(host);
    // Without the snapshot the same choice falls back to the slot lookup,
    // which fails here because GET_PLAYER_PED is broken.
    gameplay.online(nullptr);
    CHECK(gameplay.run(host, Tool::teleport_player, 0, 0) == ToolResult::no_player);
    gameplay.cancel(host);
    world.empty = 0;
    return 0;
}
