#include "gameplay/toggles.hpp"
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
    const auto god = bit(Toggle::god_mode);
    const auto never = bit(Toggle::never_wanted);
    const auto stamina = bit(Toggle::infinite_stamina);
    const auto car_god = bit(Toggle::vehicle_god_mode);
    const auto flip = bit(Toggle::auto_flip);
    const auto no_ragdoll = bit(Toggle::no_ragdoll);
    const auto ammo = bit(Toggle::infinite_ammo);
    const auto sprint = bit(Toggle::fast_run);
    const auto explosive = bit(Toggle::explosive_ammo);

    Toggles toggles;
    toggles.update(host, 0, 0);
    CHECK(world.calls == 0);

    toggles.update(host, god, 0);
    CHECK(world.invincible.contains(world.player.lo) && world.player_god && toggles.applied() == god);
    const int calls = world.calls;
    toggles.update(host, god, 100);
    CHECK(world.calls == calls);
    world.invincible.clear();
    toggles.update(host, god, 250);
    CHECK(world.invincible.contains(world.player.lo));
    toggles.update(host, 0, 260);
    CHECK(world.invincible.empty() && !world.player_god && !toggles.applied());
    const int idle = world.calls;
    toggles.update(host, 0, 600);
    CHECK(world.calls == idle);

    world = {};
    toggles = {};
    toggles.update(host, god | stamina, 0);
    CHECK(world.stamina.contains(world.player.lo) && world.invincible.contains(world.player.lo));
    world.former = world.player;
    world.player = {43, 0x4321};
    toggles.update(host, god | stamina, 250);
    CHECK(!world.stamina.contains(world.former.lo) && !world.invincible.contains(world.former.lo));
    CHECK(world.stamina.contains(world.player.lo) && world.invincible.contains(world.player.lo));
    toggles.update(host, 0, 500);
    CHECK(world.stamina.empty() && world.invincible.empty() && !toggles.applied());

    world = {};
    toggles = {};
    world.alive = false;
    toggles.update(host, god, 0);
    CHECK(world.invincible.empty() && !toggles.applied());
    world.alive = true;
    toggles.update(host, god, 250);
    CHECK(world.invincible.contains(world.player.lo));

    world = {};
    toggles = {};
    world.max_wanted = 6;
    toggles.update(host, never, 0);
    CHECK(world.max_wanted == 0 && world.wanted == 0 && world.clears == 1);
    toggles.update(host, never, 250);
    CHECK(world.clears == 1);
    world.wanted = 2;
    toggles.update(host, never, 500);
    CHECK(world.wanted == 0 && world.clears == 2);
    toggles.update(host, 0, 750);
    CHECK(world.max_wanted == 6 && !toggles.applied());
    world.max_wanted = 0;
    toggles.update(host, never, 1000);
    toggles.update(host, 0, 1250);
    CHECK(world.max_wanted == 5);
    world.max_wanted = 3;
    world.empty = PLAYER::GET_MAX_WANTED_LEVEL;
    toggles.update(host, never, 1500);
    world.empty = 0;
    toggles.update(host, 0, 1750);
    CHECK(world.max_wanted == 5);

    world = {};
    toggles = {};
    toggles.update(host, car_god, 0);
    CHECK(world.invincible.empty() && !toggles.applied());
    world.in_vehicle = true;
    const auto protected_car = [&] {
        const auto car = world.vehicle.lo;
        return world.invincible.contains(car) && world.burst_proof.contains(car) && world.strong.contains(car) &&
               world.dent_proof.contains(car) && world.rigid.contains(car) && world.shielded.contains(car);
    };
    const auto bare_car = [&] {
        return world.invincible.empty() && world.burst_proof.empty() && world.strong.empty() &&
               world.dent_proof.empty() && world.rigid.empty() && world.shielded.empty();
    };
    toggles.update(host, car_god, 250);
    CHECK(protected_car() && world.repairs == 1 && world.health == 3 && toggles.applied() == car_god);
    world.strong.clear();
    toggles.update(host, car_god, 500);
    CHECK(world.strong.empty() && world.repairs == 1);
    world.invincible.clear();
    toggles.update(host, car_god, 750);
    CHECK(protected_car() && world.repairs == 1);
    world.in_vehicle = false;
    toggles.update(host, car_god, 1000);
    CHECK(bare_car() && !toggles.applied());
    world.in_vehicle = true;
    toggles.update(host, car_god, 1250);
    CHECK(protected_car());
    toggles.update(host, 0, 1500);
    CHECK(bare_car());
    world.exists = false;
    toggles.update(host, car_god, 1750);
    CHECK(world.invincible.empty() && !toggles.applied());

    world = {};
    toggles = {};
    world.in_vehicle = true;
    world.upside_down = true;
    world.speed = 6;
    toggles.update(host, flip, 0);
    toggles.update(host, flip, 1500);
    CHECK(!world.flips);
    world.speed = 0.5f;
    toggles.update(host, flip, 1750);
    toggles.update(host, flip, 2000);
    CHECK(!world.flips);
    toggles.update(host, flip, 2750);
    CHECK(world.flips == 1 && !world.upside_down);
    world.upside_down = true;
    toggles.update(host, flip, 3000);
    world.upside_down = false;
    toggles.update(host, flip, 3250);
    world.upside_down = true;
    toggles.update(host, flip, 3500);
    toggles.update(host, flip, 4250);
    CHECK(world.flips == 1);
    toggles.update(host, flip, 4500);
    CHECK(world.flips == 2);

    world = {};
    toggles = {};
    toggles.update(host, no_ragdoll | ammo | sprint, 0);
    CHECK(world.ragdoll_off.contains(world.player.lo) && world.ammo_on.contains(world.player.lo) &&
          world.rate_set.contains(world.player.lo) && world.move_rate && *world.move_rate > 1.f &&
          toggles.applied() == (no_ragdoll | ammo | sprint));
    world.ragdoll_off.clear();
    world.ammo_on.clear();
    world.rate_set.clear();
    world.move_rate.reset();
    toggles.update(host, no_ragdoll | ammo | sprint, 250);
    CHECK(world.ragdoll_off.contains(world.player.lo) && world.ammo_on.contains(world.player.lo) &&
          world.rate_set.contains(world.player.lo) && world.move_rate);
    toggles.update(host, 0, 500);
    CHECK(world.ragdoll_off.empty() && world.ammo_on.empty() && world.rate_set.empty() &&
          !world.move_rate && !toggles.applied());

    world = {};
    toggles = {};
    toggles.update(host, no_ragdoll | ammo | sprint, 0);
    CHECK(world.ragdoll_off.contains(world.player.lo));
    world.former = world.player;
    world.player = {43, 0x4321};
    toggles.update(host, no_ragdoll | ammo | sprint, 250);
    CHECK(!world.ragdoll_off.contains(world.former.lo) && !world.ammo_on.contains(world.former.lo) &&
          !world.rate_set.contains(world.former.lo));
    CHECK(world.ragdoll_off.contains(world.player.lo) && world.ammo_on.contains(world.player.lo) &&
          world.rate_set.contains(world.player.lo));

    // Explosive ammo is a player-level cheat: it must survive a ped change even
    // while the ped-bound toggles next to it are reset and re-applied.
    world = {};
    toggles = {};
    toggles.update(host, explosive | no_ragdoll, 0);
    CHECK(world.explosive && world.ragdoll_off.contains(world.player.lo));
    world.former = world.player;
    world.player = {43, 0x4321};
    toggles.update(host, explosive | no_ragdoll, 250);
    CHECK(!world.ragdoll_off.contains(world.former.lo));
    CHECK(world.explosive);
    CHECK(world.ragdoll_off.contains(world.player.lo));
    CHECK(toggles.applied() == (explosive | no_ragdoll));
    toggles.update(host, 0, 500);
    CHECK(!world.explosive && !toggles.applied());
}
