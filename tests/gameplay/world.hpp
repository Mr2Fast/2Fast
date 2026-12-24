#pragma once

#include <vise_game.hpp>
#include <vise_story.hpp>

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace test {

struct World {
    vise::NativeHandle player{42, 0x1234}, vehicle{79, 0x5678}, former{};
    bool mission = false;
    bool alive = true;
    bool in_vehicle = false;
    bool exists = true;
    bool apply = true;
    int wanted = 3;
    int hour = 7;
    int minute = 15;
    int repairs = 0, tyres = 0, health = 0, clears = 0, changes = 0, calls = 0, washes = 0;
    std::set<std::uint64_t> invincible, stamina, frozen, burst_proof, strong, dent_proof, rigid, shielded;
    bool player_god = false;
    bool explosive = false;
    std::set<std::uint64_t> ragdoll_off, ammo_on, rate_set;
    std::optional<float> move_rate;
    int max_health = 200;
    int healed = 0;
    int armour = 0;
    int max_wanted = 5;
    bool upside_down = false;
    float speed = 0;
    int flips = 0;
    bool switching = false;
    bool waypoint = false;
    vise::Vec3 waypoint_at{};
    std::optional<float> ground;
    std::optional<float> water;
    bool scene_loaded = false;
    bool scene_active = false;
    bool focused = false;
    bool collision = true;
    bool online_signed = false;
    int online_slots = 0;
    // FasterMP stand-in peds: the pool scan hands these handles to poll(), and
    // each carries a model hash so the local-model filter can be exercised.
    std::set<std::uint64_t> peds;
    std::unordered_map<std::uint64_t, std::uint64_t> ped_models;
    std::uint64_t player_model = 0;
    vise::Vec3 position{10, 20, 30};
    float heading = 1.5f;
    int moves = 0;
    std::uint64_t failure = 0;
    std::uint64_t empty = 0;
    std::uint64_t create_native = 0x5EED5EED5EED5EEDULL;
    int load_polls = 0;
    int busy_polls = 0;
    std::int32_t create_result = 1;
    int find_polls = 0;
    bool created = false;
    bool warp_takes = true;
    int creates = 0;
    vise::NativeHandle spawned{91, 0x9100};
    vise::NativeHandle parked{};
    vise::NativeHandle seat{};
    std::uint32_t tracker = 0x3A402C7E;
    std::uint64_t requested = 0;
    std::uint64_t released = 0;
    vise::Vec3 created_at{};
    float created_heading = 0;
    std::set<std::uint64_t> cars, missions, deleted, unlocked, keyless, engines;
    // Loadout: what the ped owns, its inventory id, and give-call controls.
    std::unordered_set<std::uint64_t> invalid_weapons;
    std::unordered_map<std::uint64_t, int> weapons, items;
    int inventory = 1;
    int weapon_gives = 0, item_gives = 0;
    int weapon_give_polls = 0, item_give_polls = 0;

    static void require(bool valid, std::uint64_t hash)
    {
        if (!valid) {
            std::fprintf(stderr, "Unexpected native or arguments for %llx\n", hash);
            std::exit(1);
        }
    }

    vise_status_t invoke(std::uint64_t hash, vise_native_ctx_v1& call)
    {
        using namespace vise::natives;
        // Online polling runs every second and is not part of the tool flow,
        // so it does not count towards calls.
        if (hash == 0x68F3A3FA45CE9514ULL) {  // NETWORK_IS_SIGNED_ONLINE
            require(!call.arg_count, hash);
            call.return_count = 1;
            call.returns[0] = online_signed ? 1 : 0;
            return VISE_OK;
        }
        if (hash == 0xA1256E98DAA5A109ULL || hash == 0x968C1ECA47202CF2ULL) {  // NETWORK_IS_PLAYER_INDEX_VALID / NETWORK_IS_PLAYER_ACTIVE
            require(call.arg_count == 1, hash);
            const long long index = static_cast<long long>(call.args[0]);
            call.return_count = 1;
            call.returns[0] = (online_slots > 0 && index < online_slots) ? 1 : 0;
            return VISE_OK;
        }
        if (hash == 0x7A229EFFC2F1539CULL) {  // NETWORK_SET_SCRIPT_IS_SAFE_FOR_NETWORK_GAME
            require(call.arg_count == 1, hash);
            return VISE_OK;
        }
        ++calls;
        if (hash == failure)
            return VISE_ERR_UNAVAILABLE;
        if (hash == empty) {
            call.return_count = 0;
            return VISE_OK;
        }
        const auto& args = call.args;
        const auto count = call.arg_count;
        const vise::NativeHandle entity{args[0], args[1]};
        const auto number = [&](std::uint64_t value) {
            call.return_count = 1;
            call.returns[0] = value;
            return VISE_OK;
        };
        const auto handle = [&](vise::NativeHandle value) {
            call.return_count = 2;
            call.returns[0] = value.lo;
            call.returns[1] = value.hi;
            return VISE_OK;
        };
        const auto real = [](float value) { return static_cast<std::uint64_t>(std::bit_cast<unsigned>(value)); };
        const auto vector = [&](vise::Vec3 value) {
            call.return_count = 2;
            call.returns[0] = real(value.x) | real(value.y) << 32;
            call.returns[1] = real(value.z);
            return VISE_OK;
        };
        const auto decode = [&](int index) {
            return vise::Vec3{std::bit_cast<float>(static_cast<unsigned>(args[index])),
                              std::bit_cast<float>(static_cast<unsigned>(args[index] >> 32)),
                              std::bit_cast<float>(static_cast<unsigned>(args[index + 1]))};
        };
        const auto mark = [&](std::set<std::uint64_t>& flags, bool on) {
            if (on)
                flags.insert(entity.lo);
            else
                flags.erase(entity.lo);
        };
        const bool known = entity == player || entity == vehicle || (former.valid() && entity == former) ||
                           cars.contains(entity.lo) || (parked.valid() && entity == parked) ||
                           peds.contains(entity.lo);
        if (hash == create_native) {
            require(count == 4 && args[0] == requested, hash);
            ++creates;
            if (busy_polls > 0) {
                --busy_polls;
                return number(0);
            }
            created_at = decode(1);
            created_heading = std::bit_cast<float>(static_cast<unsigned>(args[3]));
            if (create_result == 1) {
                created = true;
                cars.insert(spawned.lo);
            }
            return number(static_cast<std::uint32_t>(create_result));
        }
        switch (hash) {
        case vise::story::mission_active_hash:
            require(!count, hash);
            return number(mission);
        case PLAYER::GET_PLAYER_PED:
            require(count == 1, hash);
            return handle(player);
        case PLAYER::PLAYER_PED_ID:
            require(!count, hash);
            return handle(player);
        case ENTITY::DOES_ENTITY_EXIST:
            require(count == 2 && entity.valid() && known, hash);
            if (cars.contains(entity.lo))
                return number(!deleted.contains(entity.lo));
            return number(entity == player || entity == former || peds.contains(entity.lo) || exists);
        case ENTITY::IS_ENTITY_DEAD:
            require(count == 2 && (entity == player || entity == vehicle || peds.contains(entity.lo)), hash);
            return number(!alive);
        case ENTITY::IS_ENTITY_A_PED:
            require(count == 2 && known, hash);
            return number(entity == player || peds.contains(entity.lo));
        case PED::IS_PED_HUMAN:
            require(count == 2 && known, hash);
            return number(entity == player || peds.contains(entity.lo));
        case ENTITY::GET_ENTITY_MODEL: {
            require(count == 2 && known, hash);
            if (entity == player)
                return number(player_model);
            const auto model = ped_models.find(entity.lo);
            return number(model != ped_models.end() ? model->second : 0ULL);
        }
        case PED::GET_VEHICLE_PED_IS_USING:
            require(count == 3 && entity == player && args[2] == 0, hash);
            return handle(seat.valid() ? seat : in_vehicle ? vehicle : vise::NativeHandle{});
        case VEHICLE::SET_VEHICLE_FIXED:
            require(count == 2 && entity == vehicle && in_vehicle && exists, hash);
            ++repairs;
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_TYRE_FIXED:
            require(count == 3 && entity == vehicle && args[2] < 8, hash);
            tyres |= 1 << args[2];
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_ENGINE_HEALTH:
        case VEHICLE::SET_VEHICLE_BODY_HEALTH:
        case VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH:
            require(count == 3 && entity == vehicle && args[2] == std::bit_cast<unsigned>(1.f), hash);
            ++health;
            return VISE_OK;
        case VEHICLE::GET_VEHICLE_ENGINE_HEALTH:
        case VEHICLE::GET_VEHICLE_BODY_HEALTH:
        case VEHICLE::GET_VEHICLE_PETROL_TANK_HEALTH:
            require(count == 2 && entity == vehicle, hash);
            return number(std::bit_cast<unsigned>(apply && repairs ? 1.f : 0.4f));
        case PLAYER::GET_PLAYER_WANTED_LEVEL:
            require(count == 2 && entity == player, hash);
            return number(wanted);
        case PLAYER::CLEAR_PLAYER_WANTED_LEVEL:
            require(count == 2 && entity == player && wanted > 0, hash);
            ++clears;
            if (apply)
                wanted = 0;
            return VISE_OK;
        case CLOCK::SET_CLOCK_TIME:
            require(count == 4 && args[0] < 24 && !args[1] && !args[2] && !args[3], hash);
            ++changes;
            if (apply) {
                hour = static_cast<int>(args[0]);
                minute = 0;
            }
            return VISE_OK;
        case CLOCK::GET_CLOCK_HOURS:
            require(!count, hash);
            return number(hour);
        case CLOCK::GET_CLOCK_MINUTES:
            require(!count, hash);
            return number(minute);
        case ENTITY::SET_ENTITY_INVINCIBLE:
            require(count == 3 && known, hash);
            mark(invincible, args[2] != 0);
            return VISE_OK;
        case PLAYER::SET_PLAYER_INVINCIBLE:
            require(count == 2 && !args[0], hash);
            player_god = args[1] != 0;
            return VISE_OK;
        case PLAYER::_SET_EXPLOSIVE_AMMO_CHEAT:
            require(count == 2 && !args[0], hash);
            explosive = args[1] != 0;
            return VISE_OK;
        case PED::SET_PED_CONFIG_FLAG:
            require(count == 4 && known && entity != vehicle && args[2] == 540, hash);
            mark(stamina, args[3] != 0);
            return VISE_OK;
        case PED::SET_PED_CAN_RAGDOLL:
            require(count == 3 && known, hash);
            mark(ragdoll_off, !args[2]);
            return VISE_OK;
        case WEAPON::_SET_PED_INFINITE_AMMO_ALL:
            require(count == 3 && known, hash);
            mark(ammo_on, args[2] != 0);
            return VISE_OK;
        case PED::SET_PED_MOVE_RATE_OVERRIDE:
            require(count == 3 && known, hash);
            mark(rate_set, true);
            move_rate = std::bit_cast<float>(static_cast<unsigned>(args[2]));
            return VISE_OK;
        case PED::_CLEAR_PED_MOVE_RATE_OVERRIDE:
            require(count == 2 && known, hash);
            mark(rate_set, false);
            move_rate.reset();
            return VISE_OK;
        case PED::GET_PED_MAX_HEALTH:
            require(count == 2 && known, hash);
            return number(max_health);
        case ENTITY::SET_ENTITY_HEALTH:
            require(count == 7 && known && static_cast<std::int32_t>(args[2]) > 0 && !args[3] && !args[4] &&
                        !args[5] && !args[6],
                    hash);
            ++healed;
            return VISE_OK;
        case PED::_FORCE_SET_PED_ARMOUR_ON_BODY_PART:
            require(count == 5 && known && args[2] == std::bit_cast<unsigned>(1.f) && args[3] < 6 && !args[4],
                    hash);
            ++armour;
            return VISE_OK;
        case PLAYER::GET_MAX_WANTED_LEVEL:
            require(!count, hash);
            return number(max_wanted);
        case PLAYER::SET_MAX_WANTED_LEVEL:
            require(count == 1 && args[0] <= 6, hash);
            max_wanted = static_cast<int>(args[0]);
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_TYRES_CAN_BURST:
            require(count == 3 && entity == vehicle, hash);
            mark(burst_proof, !args[2]);
            return VISE_OK;
        case ENTITY::GET_ENTITY_ROTATION:
            require(count == 3 && entity == vehicle && args[2] == 2, hash);
            return vector({0.1f, upside_down ? 3.1f : -0.2f, 1.f});
        case ENTITY::GET_ENTITY_CAN_BE_DAMAGED:
            require(count == 2 && entity == vehicle, hash);
            return number(!invincible.contains(entity.lo));
        case VEHICLE::SET_VEHICLE_STRONG:
            require(count == 3 && entity == vehicle, hash);
            mark(strong, args[2] != 0);
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED:
            require(count == 3 && entity == vehicle, hash);
            mark(dent_proof, !args[2]);
            return VISE_OK;
        case VEHICLE::_SET_VEHICLE_DEFORMATION_DISABLED:
            require(count == 3 && entity == vehicle, hash);
            mark(rigid, args[2] != 0);
            return VISE_OK;
        case VEHICLE::_SHIELD_VEHICLE_PROOFS:
            require(count == 3 && entity == vehicle, hash);
            mark(shielded, !args[2]);
            return VISE_OK;
        case ENTITY::GET_ENTITY_SPEED:
            require(count == 2 && known, hash);
            return number(real(speed));
        case VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY:
            require(count == 5 && entity == vehicle && !args[2] && !args[3] && !args[4], hash);
            ++flips;
            upside_down = false;
            return number(1);
        case STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS:
            require(!count, hash);
            return number(switching);
        case MAP::IS_WAYPOINT_ACTIVE:
            require(!count, hash);
            return number(waypoint);
        case MAP::_GET_WAYPOINT_COORDS:
            require(!count && waypoint, hash);
            return vector(waypoint_at);
        case ENTITY::GET_ENTITY_COORDS:
            require(count == 3 && known && args[2] == 1, hash);
            return vector(position);
        case ENTITY::GET_ENTITY_HEADING:
            require(count == 2 && known, hash);
            return number(real(heading));
        case ENTITY::FREEZE_ENTITY_POSITION:
            require(count == 3 && known, hash);
            mark(frozen, args[2] != 0);
            return VISE_OK;
        case STREAMING::SET_FOCUS_POS_AND_VEL:
            require(count == 4, hash);
            focused = true;
            return VISE_OK;
        case STREAMING::CLEAR_FOCUS:
            require(!count, hash);
            focused = false;
            return VISE_OK;
        case STREAMING::REQUEST_COLLISION_AT_COORD:
            require(count == 2, hash);
            return VISE_OK;
        case STREAMING::LOAD_SCENE_START_SPHERE:
            require(count == 4 && std::bit_cast<float>(static_cast<unsigned>(args[2])) > 0, hash);
            scene_active = true;
            return number(1);
        case STREAMING::IS_LOAD_SCENE_LOADED:
            require(!count, hash);
            return number(scene_loaded);
        case STREAMING::LOAD_SCENE_STOP:
            require(!count, hash);
            scene_active = false;
            return VISE_OK;
        case MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD:
            require(count == 4 && args[2] && decode(0).z == 1000.f, hash);
            if (ground)
                *reinterpret_cast<float*>(args[2]) = *ground;
            return number(ground.has_value());
        case WATER::GET_WATER_HEIGHT_NO_WAVES:
            require(count == 3 && args[2], hash);
            if (water)
                *reinterpret_cast<float*>(args[2]) = *water;
            return number(water.has_value());
        case ENTITY::_SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET:
            require(count == 8 && known && frozen.contains(entity.lo), hash);
            position = decode(2);
            heading = std::bit_cast<float>(static_cast<unsigned>(args[4]));
            ++moves;
            return VISE_OK;
        case ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY:
            require(count == 2 && known, hash);
            return number(collision);
        case STREAMING::REQUEST_MODEL:
            require(count == 1 && args[0], hash);
            requested = args[0];
            return VISE_OK;
        case STREAMING::HAS_MODEL_LOADED:
            require(count == 1 && args[0] == requested, hash);
            if (load_polls > 0) {
                --load_polls;
                return number(0);
            }
            return number(1);
        case STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED:
            require(count == 1 && args[0], hash);
            released = args[0];
            return VISE_OK;
        case VEHICLE::GET_CLOSEST_VEHICLE:
            require(count == 5 && args[3] == requested && args[4] == 71 &&
                    std::bit_cast<float>(static_cast<unsigned>(args[2])) > 0, hash);
            if (created && find_polls-- <= 0)
                return handle(spawned);
            return handle(parked);
        case ENTITY::SET_ENTITY_AS_MISSION_ENTITY:
            require(count == 4 && known && args[2] && args[3], hash);
            missions.insert(entity.lo);
            return VISE_OK;
        case VEHICLE::_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE:
            require(count == 3 && cars.contains(entity.lo) && args[2] == 0x8C570222, hash);
            return number(tracker);
        case VEHICLE::_REMOVE_MOD_ITEM_FROM_VEHICLE:
            require(count == 3 && cars.contains(entity.lo) && args[2] == tracker && tracker, hash);
            tracker = 0;
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_DOORS_LOCKED:
            require(count == 3 && cars.contains(entity.lo) && args[2] == 1, hash);
            unlocked.insert(entity.lo);
            return VISE_OK;
        case VEHICLE::_SET_VEHICLE_NEEDS_KEYS:
        case VEHICLE::_SET_VEHICLE_NEVER_UNLOCKS:
            require(count == 3 && cars.contains(entity.lo) && !args[2], hash);
            keyless.insert(entity.lo);
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_ENGINE_ON:
            require(count == 5 && cars.contains(entity.lo) && args[2], hash);
            engines.insert(entity.lo);
            return VISE_OK;
        case TASK::TASK_WARP_PED_INTO_VEHICLE:
            require(count == 5 && entity == player && cars.contains(args[2]) && static_cast<std::int32_t>(args[4]) == -1,
                    hash);
            if (warp_takes)
                seat = {args[2], args[3]};
            return VISE_OK;
        case ENTITY::_DELETE_ENTITY_DEFERRED:
            require(count == 2 && cars.contains(entity.lo), hash);
            deleted.insert(entity.lo);
            return VISE_OK;
        case VEHICLE::SET_VEHICLE_DIRT_LEVEL:
            require(count == 3 && entity == vehicle && args[2] == 0, hash);
            ++washes;
            return VISE_OK;
        case WEAPON::IS_WEAPON_VALID:
            require(count == 1, hash);
            return number(!invalid_weapons.contains(args[0]));
        case WEAPON::GIVE_LOADOUT_TO_PED:
            require(count == 6 && entity == player && args[2] && args[3] <= 1 && args[4] <= 1 && args[5] <= 1,
                    hash);
            ++weapon_gives;
            if (weapon_give_polls > 0) {
                --weapon_give_polls;
                return VISE_OK;
            }
            ++weapons[args[2]];
            return VISE_OK;
        case WEAPON::HAS_PED_GOT_WEAPON:
            // The ped handle takes two argument slots, so the call is 5 wide.
            require(count == 5 && entity == player && args[2] && !args[3] && !args[4], hash);
            return number(weapons.contains(args[2]));
        case WEAPON::SET_CURRENT_PED_WEAPON:
            // Equipping is the give path now (GTA VI 1.0.2.1 ground truth):
            // (ped[2], hash, equipNow, attachPoint, p4, p5, command) -> void.
            require(count == 8 && entity == player && args[2] && args[3] && !args[4] &&
                        static_cast<std::int32_t>(args[7]) == 4,
                    hash);
            ++weapon_gives;
            if (weapon_give_polls > 0) {
                --weapon_give_polls;
                return VISE_OK;
            }
            ++weapons[args[2]];
            return VISE_OK;
        case WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON:
            // (ped[2]) -> bool. Tops the magazine; the give itself already landed.
            require(count == 2 && entity == player, hash);
            return number(1);
        case WEAPON::_GIVE_WEAPON_TO_PED_WITH_OPTIONS:
            // Layout 2 carries the key in a third slot, making the call 12 wide.
            require(entity == player && (count == 11 || count == 12) && (args[2] || args[3]) &&
                        args[count - 1] <= 1,
                    hash);
            ++item_gives;
            if (item_give_polls > 0) {
                --item_give_polls;
                return VISE_OK;
            }
            ++items[count == 12 ? args[3] : args[2]];
            return VISE_OK;
        case INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED:
            require(count == 2 && entity == player, hash);
            return number(static_cast<std::uint64_t>(inventory));
        case INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID:
            require(count == 3 && args[0] == static_cast<std::uint64_t>(inventory) && !args[2], hash);
            return number(items.contains(args[1]) ? 1 : 0);
        default:
            require(false, hash);
            return VISE_ERR_UNAVAILABLE;
        }
    }
};

}
