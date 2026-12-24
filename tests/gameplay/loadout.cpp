#include "gameplay/loadout/catalog.hpp"
#include "gameplay/loadout/giver.hpp"
#include "world.hpp"

#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expression); \
    std::exit(1); \
} } while (false)

namespace {

using namespace fast;
using namespace fast::loadout;
namespace lcat = fast::loadout::catalog;

test::World world;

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
    api.resolve_native_name = [](void*, vise_str_view_t, uint64_t*) { return VISE_ERR_NOT_FOUND; };
    return api;
}

ToolResult settle(Giver& giver, vise::Host host, std::uint64_t& now, int ticks = 400)
{
    for (int i = 0; i < ticks; ++i) {
        now += 16;
        if (const auto result = giver.update(host, now); result != ToolResult::none)
            return result;
    }
    return ToolResult::none;
}

int group_of(std::span<const lcat::Group> groups, std::string_view label)
{
    for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
        if (groups[i].label == label)
            return i;
    }
    return -1;
}

}

int main()
{
    auto api = make_host();
    const vise::Host host(&api);
    std::uint64_t now = 0;

    // Single weapon: grant, verify, done.
    {
        world = {};
        Giver giver;
        const auto* entry = lcat::weapon(0);
        CHECK(entry);
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::giving);
        CHECK(giver.busy() && giver.progress() == 0);
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(!giver.busy());
        CHECK(world.weapons.contains(entry->hash) && world.weapons[entry->hash] == 1);
        CHECK(world.weapon_gives == 1);
    }

    // Invalid weapon is skipped at request time.
    {
        world = {};
        world.invalid_weapons.insert(lcat::weapon(0)->hash);
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::give_failed);
        CHECK(!giver.busy() && !world.weapon_gives);
    }

    // Bad index.
    {
        world = {};
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 9999, now) == ToolResult::give_failed);
        CHECK(giver.request(host, Tool::give_all_weapons, 99, now) == ToolResult::give_failed);
        CHECK(giver.request(host, Tool::give_item, 9999, now) == ToolResult::give_failed);
        CHECK(giver.request(host, Tool::give_all_items, 99, now) == ToolResult::give_failed);
    }

    // No player.
    {
        world = {};
        world.player = {};
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::no_player);
    }

    // Batch: give every sidearm.
    {
        world = {};
        Giver giver;
        const auto groups = lcat::weapon_groups();
        const int sidearms = group_of(groups, "Sidearms");
        CHECK(sidearms >= 0);
        CHECK(groups[sidearms].count == 13);
        CHECK(giver.request(host, Tool::give_all_weapons, sidearms, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(world.weapon_gives == 13 && world.weapons.size() == 13);
    }

    // Batch with one invalid weapon: it is skipped, the rest still land.
    {
        world = {};
        Giver giver;
        const auto groups = lcat::weapon_groups();
        const int sidearms = group_of(groups, "Sidearms");
        world.invalid_weapons.insert(lcat::weapon(groups[sidearms].first)->hash);
        CHECK(giver.request(host, Tool::give_all_weapons, sidearms, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(world.weapon_gives == 12 && world.weapons.size() == 12);
    }

    // Layout retry: the first layout does not take, the second does.
    {
        world = {};
        world.weapon_give_polls = 1;
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(world.weapon_gives == 2 && world.weapons.size() == 1);
    }

    // Give native never takes: three layouts, then give_failed.
    {
        world = {};
        world.weapon_give_polls = 1000;
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now, 600) == ToolResult::give_failed);
        CHECK(!giver.busy() && world.weapon_gives == 3);
    }

    // Give native unavailable outright.
    {
        world = {};
        world.failure = vise::natives::WEAPON::SET_CURRENT_PED_WEAPON;
        Giver giver;
        CHECK(giver.request(host, Tool::give_weapon, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::unavailable);
        CHECK(!giver.busy());
    }

    // Single item.
    {
        world = {};
        Giver giver;
        const auto* entry = lcat::item(0);
        CHECK(entry);
        CHECK(giver.request(host, Tool::give_item, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(world.items.contains(entry->hash) && world.item_gives == 1);
    }

    // Batch items on top of an already-owned item.
    {
        world = {};
        Giver giver;
        const auto groups = lcat::item_groups();
        CHECK(giver.request(host, Tool::give_item, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(giver.request(host, Tool::give_all_items, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now) == ToolResult::given);
        CHECK(world.items.size() == groups[0].count && world.item_gives == 1 + groups[0].count);
        CHECK(world.items[lcat::item(0)->hash] == 2);
    }

    // No inventory: verification can never pass.
    {
        world = {};
        world.inventory = 0;
        Giver giver;
        CHECK(giver.request(host, Tool::give_item, 0, now) == ToolResult::giving);
        CHECK(settle(giver, host, now, 600) == ToolResult::give_failed);
        CHECK(!giver.busy());
    }

    std::puts("loadout tests passed");
}