#include "aimbot.hpp"
#include "gameplay/natives.hpp"

#include <vise_game.hpp>

#include <cmath>

namespace fast {

using vise::game::NativeInvoker;
using vise::game::joaat32;
using vise::NativeHandle;
using vise::Vec3;
using namespace vise::natives;

namespace {

// Verified GTA VI 1.0.2.1 hashes. GET_CLOSEST_PED writes the ped handle into an
// out-pointer and returns a BOOL, so it is invoked with invoke_void + the buffer.
constexpr std::uint64_t kClosestPed = PED::GET_CLOSEST_PED;               // 0x58807E9B3CC54789
constexpr std::uint64_t kBoneCoords = PED::GET_PED_BONE_COORDS;           // 0xBF1794B1E83F8039
constexpr std::uint64_t kEntityCoords = ENTITY::GET_ENTITY_COORDS;        // 0x6C660BB25792A0F9
constexpr std::uint64_t kCamCoord = CAMERA::GET_GAMEPLAY_CAM_COORD;       // 0xF467A691A6ACDFDF
constexpr std::uint64_t kSetCamAngles = 0xE18B647351886512ULL;            // _CAM_SET_GAMEPLAY_HEADING_AND_PITCH
constexpr std::uint64_t kAimCamActive = CAMERA::IS_AIM_CAM_ACTIVE;        // 0x46F61F889670BA90
constexpr std::uint64_t kPedIsPlayer = PED::IS_PED_A_PLAYER;              // 0x73934974EDACB3CB
constexpr std::uint64_t kShootBullet = MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS; // 0x389F90D37989AB34

constexpr float kHeadHeight = 1.45f;
constexpr float kChestHeight = 1.05f;
constexpr float kPelvisHeight = 0.60f;
constexpr float kBulletSpeed = 60.f;
constexpr float kPi = 3.14159265f;
constexpr float kTau = 6.28318531f;

constexpr std::uint32_t kHeadTag = joaat32("SKEL_HEAD");
constexpr std::uint32_t kChestTag = joaat32("SKEL_SPINE3");
constexpr std::uint32_t kPelvisTag = joaat32("SKEL_PELVIS");

float aim_height(aim::Bone bone) noexcept
{
    switch (bone) {
    case aim::Bone::head: return kHeadHeight;
    case aim::Bone::chest: return kChestHeight;
    default: return kPelvisHeight;
    }
}

std::uint32_t bone_tag(aim::Bone bone) noexcept
{
    switch (bone) {
    case aim::Bone::head: return kHeadTag;
    case aim::Bone::chest: return kChestTag;
    default: return kPelvisTag;
    }
}

float lerp_angle(float from, float to, float t) noexcept
{
    float delta = to - from;
    while (delta > kPi) delta -= kTau;
    while (delta < -kPi) delta += kTau;
    return from + delta * t;
}

} // namespace

void Aimbot::update(vise::Host host, const aim::Options& options, std::uint64_t now) noexcept
{
    (void)now;
    if (!options.enabled) {
        have = false;
        has_target = false;
        return;
    }

    const NativeInvoker game(host);
    const auto ped = vise::game::Player::local(game).ped_handle();
    if (!available(game, ped)) {
        have = false;
        has_target = false;
        return;
    }

    // Optional: only steer the camera while the player is actually aiming.
    if (options.only_aiming && !game.call<bool>(kAimCamActive))
        return;

    const auto cam = read_vec3(game, kCamCoord);
    const auto origin = read_vec3(game, kEntityCoords, ped, true);
    if (!cam || !origin)
        return;

    // Lock onto the closest ped around the player (out-param style native).
    alignas(16) NativeHandle found{};
    const bool ok = game.invoke_void(kClosestPed, Vec3{origin->x, origin->y, origin->z},
                                     static_cast<float>(options.range), false, true, &found,
                                     false, false, true, false);
    if (!ok || !found.valid() || found == ped || !available(game, found)) {
        has_target = false;
        return;
    }

    const auto filter = static_cast<aim::Filter>(options.filter);
    if (filter == aim::Filter::players && !game.call<bool>(kPedIsPlayer, found)) {
        has_target = false;
        return;
    }

    // Aim point: prefer a real bone position, fall back to body height offset.
    const auto bone = static_cast<aim::Bone>(options.bone);
    Vec3 aim_point{};
    const auto bone_at = game.try_call<Vec3>(kBoneCoords, found, bone_tag(bone), Vec3{0.f, 0.f, 0.f});
    if (bone_at && std::isfinite(bone_at->x) && std::isfinite(bone_at->y) && std::isfinite(bone_at->z) &&
        (bone_at->x != 0.f || bone_at->y != 0.f || bone_at->z != 0.f)) {
        aim_point = *bone_at;
    } else {
        const auto pos = read_vec3(game, kEntityCoords, found, true);
        if (!pos) {
            has_target = false;
            return;
        }
        aim_point = Vec3{pos->x, pos->y, pos->z + aim_height(bone)};
    }

    // Optional lead: push the aim point along the target's velocity.
    if (options.prediction) {
        const auto velocity = vise::game::Entity(game, found).speed_vector(false);
        const float dx = aim_point.x - cam->x;
        const float dy = aim_point.y - cam->y;
        const float dz = aim_point.z - cam->z;
        const float travel = std::sqrt(dx * dx + dy * dy + dz * dz) / kBulletSpeed;
        aim_point = Vec3{aim_point.x + velocity.x * travel,
                         aim_point.y + velocity.y * travel,
                         aim_point.z + velocity.z * travel};
    }

    // Direction from camera to aim point -> world heading + pitch (radians).
    const float dx = aim_point.x - cam->x;
    const float dy = aim_point.y - cam->y;
    const float dz = aim_point.z - cam->z;
    float target_heading = std::atan2(-dx, dy);
    float target_pitch = std::atan2(dz, std::sqrt(dx * dx + dy * dy));

    if (have) {
        const float t = 1.f - 0.9f * (static_cast<float>(options.smooth) / 100.f);
        target_heading = lerp_angle(heading, target_heading, t);
        target_pitch = pitch + (target_pitch - pitch) * t;
    }
    heading = target_heading;
    pitch = target_pitch;
    have = true;
    has_target = true;

    game.invoke_void(kSetCamAngles, heading, pitch, 0.f, false);

    if (options.auto_fire)
        game.invoke_void(kShootBullet, Vec3{cam->x, cam->y, cam->z}, aim_point, 25, false,
                         std::uint32_t{0}, ped, false, 1.f, false);
}

}