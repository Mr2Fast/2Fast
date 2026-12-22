#include "toggles.hpp"
#include "natives.hpp"

namespace veyron {

using vise::game::NativeInvoker;
using vise::NativeHandle;
using namespace vise::natives;

static constexpr std::uint8_t ped_toggles = bit(Toggle::god_mode) | bit(Toggle::infinite_stamina);
static constexpr std::uint8_t vehicle_toggles = bit(Toggle::vehicle_god_mode) | bit(Toggle::auto_flip);
static constexpr std::int32_t default_max_wanted = 5;

void Toggles::update(vise::Host host, std::uint8_t wanted, std::uint64_t now) noexcept
{
    if (!wanted && !active) {
        requested = 0;
        rolling = false;
        return;
    }
    if (wanted == requested && now < next)
        return;
    requested = wanted;
    next = now + 250;

    const NativeInvoker game(host);
    const auto current = vise::game::Player::local(game).ped_handle();
    if (!available(game, current))
        return;
    update_ped(host, current, wanted);
    update_vehicle(host, current, wanted, now);
}

void Toggles::update_ped(vise::Host host, NativeHandle current, std::uint8_t wanted) noexcept
{
    const NativeInvoker game(host);
    if (ped.valid() && ped != current && (active & ped_toggles)) {
        if (game.call<bool>(ENTITY::DOES_ENTITY_EXIST, ped)) {
            if (active & bit(Toggle::god_mode))
                vise::game::Entity(game, ped).set_invincible(false);
            if (active & bit(Toggle::infinite_stamina))
                vise::game::Ped(game, ped).set_infinite_stamina(false);
        }
        active &= ~ped_toggles;
    }
    ped = current;

    const auto apply = [&](Toggle toggle, auto&& set) {
        const auto flag = bit(toggle);
        if (wanted & flag) {
            if (set(true))
                active |= flag;
        } else if (active & flag) {
            set(false);
            active &= ~flag;
        }
    };
    apply(Toggle::god_mode, [&](bool on) {
        const bool entity = game.invoke_void(ENTITY::SET_ENTITY_INVINCIBLE, current, on);
        return game.invoke_void(PLAYER::SET_PLAYER_INVINCIBLE, std::int32_t{0}, on) && entity;
    });
    apply(Toggle::infinite_stamina, [&](bool on) {
        return vise::game::Ped(game, current).set_infinite_stamina(on);
    });

    const auto never = bit(Toggle::never_wanted);
    if (wanted & never) {
        if (!(active & never)) {
            const auto cap = read_int(game, PLAYER::GET_MAX_WANTED_LEVEL);
            max_wanted = cap && *cap > 0 && *cap <= vise::game::Player::kMaxWantedLevel
                ? *cap : default_max_wanted;
        }
        if (game.invoke_void(PLAYER::SET_MAX_WANTED_LEVEL, std::int32_t{0}))
            active |= never;
        const auto stars = read_int(game, PLAYER::GET_PLAYER_WANTED_LEVEL, current);
        if (stars && *stars > 0)
            game.invoke_void(PLAYER::CLEAR_PLAYER_WANTED_LEVEL, current);
    } else if (active & never) {
        game.invoke_void(PLAYER::SET_MAX_WANTED_LEVEL, max_wanted);
        active &= ~never;
    }
}

static bool shield(NativeInvoker game, NativeHandle car, bool on) noexcept
{
    const bool invincible = game.invoke_void(ENTITY::SET_ENTITY_INVINCIBLE, car, on);
    const bool strong = game.invoke_void(VEHICLE::SET_VEHICLE_STRONG, car, on);
    const bool visible = game.invoke_void(VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED, car, !on);
    const bool rigid = game.invoke_void(VEHICLE::_SET_VEHICLE_DEFORMATION_DISABLED, car, on);
    const bool proofs = game.invoke_void(VEHICLE::_SHIELD_VEHICLE_PROOFS, car, !on);
    const bool tyres = game.invoke_void(VEHICLE::SET_VEHICLE_TYRES_CAN_BURST, car, !on);
    return invincible && strong && visible && rigid && proofs && tyres;
}

static void repair_damage(NativeInvoker game, NativeHandle car) noexcept
{
    const auto worn = [&](std::uint64_t hash) {
        const auto health = read_float(game, hash, car);
        return health && *health < 0.995f;
    };
    if (!worn(VEHICLE::GET_VEHICLE_ENGINE_HEALTH) && !worn(VEHICLE::GET_VEHICLE_BODY_HEALTH) &&
        !worn(VEHICLE::GET_VEHICLE_PETROL_TANK_HEALTH))
        return;
    const vise::game::Vehicle ride(game, car);
    if (ride.repair()) {
        ride.set_engine_health(1.f);
        ride.set_body_health(1.f);
        ride.set_petrol_tank_health(1.f);
    }
}

static bool rolled_over(NativeInvoker game, NativeHandle car) noexcept
{
    constexpr float tipping = 1.05f;
    const auto rotation = read_vec3(game, ENTITY::GET_ENTITY_ROTATION, car, std::int32_t{2});
    const auto speed = read_float(game, ENTITY::GET_ENTITY_SPEED, car);
    return rotation && speed && *speed < 3.f &&
           (std::abs(rotation->x) > tipping || std::abs(rotation->y) > tipping);
}

void Toggles::update_vehicle(vise::Host host, NativeHandle current, std::uint8_t wanted,
                             std::uint64_t now) noexcept
{
    const NativeInvoker game(host);
    const auto god = bit(Toggle::vehicle_god_mode);
    NativeHandle car{};
    if (wanted & vehicle_toggles) {
        const auto using_now = game.try_call<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, current, false);
        if (using_now && available(game, *using_now))
            car = *using_now;
    }
    if ((active & god) && (vehicle != car || !(wanted & god))) {
        if (vehicle.valid() && game.call<bool>(ENTITY::DOES_ENTITY_EXIST, vehicle))
            shield(game, vehicle, false);
        active &= ~god;
    }
    vehicle = car;
    if (!car.valid()) {
        rolling = false;
        return;
    }

    if (wanted & god) {
        const bool exposed = !(active & god) || read_int(game, ENTITY::GET_ENTITY_CAN_BE_DAMAGED, car) != 0;
        if (exposed && shield(game, car, true))
            active |= god;
        repair_damage(game, car);
    }
    if (!(wanted & bit(Toggle::auto_flip)) || !rolled_over(game, car)) {
        rolling = false;
        return;
    }
    if (!rolling) {
        rolling = true;
        rolled_since = now;
    } else if (now - rolled_since >= 1000 && vise::game::Vehicle(game, car).set_on_ground_properly(false, 0, false)) {
        rolling = false;
    }
}

}
