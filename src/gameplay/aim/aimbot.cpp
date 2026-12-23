#include "aimbot.hpp"
#include "gameplay/natives.hpp"

#include <vise_game.hpp>

#include <algorithm>
#include <array>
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
constexpr std::uint64_t kCamRot = CAMERA::GET_GAMEPLAY_CAM_ROT;           // 0xA7D6A859FDAD2D4A
constexpr std::uint64_t kSetCamAngles = 0xE18B647351886512ULL;            // _CAM_SET_GAMEPLAY_HEADING_AND_PITCH
constexpr std::uint64_t kAimCamActive = CAMERA::IS_AIM_CAM_ACTIVE;        // 0x46F61F889670BA90
constexpr std::uint64_t kPedIsPlayer = PED::IS_PED_A_PLAYER;              // 0x73934974EDACB3CB
constexpr std::uint64_t kShootBullet = MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS; // 0x389F90D37989AB34
constexpr std::uint64_t kHealth = ENTITY::GET_ENTITY_HEALTH;              // 0x158C3F087DC97878
constexpr std::uint64_t kLosProbe =
    SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE;          // 0x5CE1AA79C886F927

constexpr float kHeadHeight = 1.45f;
constexpr float kChestHeight = 1.05f;
constexpr float kPelvisHeight = 0.60f;
constexpr float kBulletSpeed = 60.f;
constexpr float kPi = 3.14159265f;
constexpr float kTau = 6.28318531f;
constexpr float kDegToRad = kPi / 180.f;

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

// Camera forward vector from gameplay camera rotation (heading, pitch, roll in
// degrees). Matches the heading convention used when steering the camera:
// heading 0 looks along +Y, heading 90 looks along -X.
Vec3 camera_forward(const Vec3& rot) noexcept
{
    const float heading = rot.z * kDegToRad;
    const float pitch = rot.x * kDegToRad;
    return Vec3{-std::sin(heading) * std::cos(pitch), std::cos(heading) * std::cos(pitch),
                std::sin(pitch)};
}

struct Candidate {
    NativeHandle ped{};
    Vec3 aim_point{};
    float distance = 0.f;   // metres from the local ped
    float angle = 9999.f;   // degrees away from the camera forward
    int health = 0;
};

} // namespace

void Aimbot::update(vise::Host host, const aim::Options& options, const online::State& players,
                    std::uint64_t now) noexcept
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

    const auto rot = read_vec3(game, kCamRot);
    const Vec3 forward = rot ? camera_forward(*rot) : Vec3{0.f, 1.f, 0.f};
    const auto filter = static_cast<aim::Filter>(options.filter);
    const auto priority = static_cast<aim::Priority>(options.priority);
    const float cone = static_cast<float>(options.fov) * kDegToRad;
    const float cone_cos = std::cos(cone);
    const float range = static_cast<float>(options.range);

    // Candidates: the closest ped around the player plus every online player
    // ped that is in range. Each is filtered, cone-gated and (optionally)
    // checked for line of sight before it is scored.
    std::array<Candidate, online::max_players + 1> candidates{};
    int count = 0;

    alignas(16) NativeHandle closest{};
    const bool found_closest = game.invoke_void(kClosestPed, Vec3{origin->x, origin->y, origin->z},
                                                range, false, true, &closest, false, false, true,
                                                false);
    const auto consider = [&](NativeHandle handle, bool known_player) {
        if (count >= static_cast<int>(candidates.size()))
            return;
        if (!handle.valid() || handle == ped || !available(game, handle))
            return;
        // known_player peds came from the player list (official slot or a
        // FasterMP stand-in already verified as human), so skip the ped-is-
        // player probe that stand-ins would fail.
        if (filter == aim::Filter::players && !known_player && !game.call<bool>(kPedIsPlayer, handle))
            return;
        const auto position = read_vec3(game, kEntityCoords, handle, true);
        if (!position)
            return;
        const float dx = position->x - origin->x;
        const float dy = position->y - origin->y;
        const float dz = position->z - origin->z;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (distance > range)
            return;

        // Aim point: prefer a real bone position, fall back to body height offset.
        const auto bone = static_cast<aim::Bone>(options.bone);
        Vec3 aim_point{};
        const auto bone_at = game.try_call<Vec3>(kBoneCoords, handle, bone_tag(bone), Vec3{0.f, 0.f, 0.f});
        if (bone_at && std::isfinite(bone_at->x) && std::isfinite(bone_at->y) && std::isfinite(bone_at->z) &&
            (bone_at->x != 0.f || bone_at->y != 0.f || bone_at->z != 0.f)) {
            aim_point = *bone_at;
        } else {
            aim_point = Vec3{position->x, position->y, position->z + aim_height(bone)};
        }

        // Crosshair cone gate: the candidate must sit inside the configured cone.
        const float tx = aim_point.x - cam->x;
        const float ty = aim_point.y - cam->y;
        const float tz = aim_point.z - cam->z;
        const float length = std::sqrt(tx * tx + ty * ty + tz * tz);
        if (length < 0.001f)
            return;
        const float dot = (tx * forward.x + ty * forward.y + tz * forward.z) / length;
        if (dot < cone_cos)
            return;
        const float angle = std::acos(std::clamp(dot, -1.f, 1.f)) / kDegToRad;

        // Optional line of sight. Fail open when the probe native misbehaves so
        // a broken probe never blinds the aimbot.
        if (options.los) {
            const auto los = game.try_call<bool>(kLosProbe, cam->x, cam->y, cam->z, handle, 0x7, ped, ped);
            if (los && !*los)
                return;
        }

        Candidate& slot = candidates[static_cast<std::size_t>(count)];
        slot.ped = handle;
        slot.aim_point = aim_point;
        slot.distance = distance;
        slot.angle = angle;
        slot.health = read_int(game, kHealth, handle).value_or(0);
        ++count;
    };

    if (found_closest && closest.valid())
        consider(closest, false);
    for (unsigned i = 0; i < players.count; ++i)
        consider(players.peds[i], true);

    if (count == 0) {
        has_target = false;
        return;
    }

    // Pick the best candidate for the chosen priority.
    int best = 0;
    for (int i = 1; i < count; ++i) {
        const Candidate& a = candidates[static_cast<std::size_t>(i)];
        const Candidate& b = candidates[static_cast<std::size_t>(best)];
        switch (priority) {
        case aim::Priority::crosshair:
            if (a.angle < b.angle)
                best = i;
            break;
        case aim::Priority::weakest:
            if (a.health < b.health || (a.health == b.health && a.distance < b.distance))
                best = i;
            break;
        case aim::Priority::nearest:
        default:
            if (a.distance < b.distance)
                best = i;
            break;
        }
    }

    const Candidate& target = candidates[static_cast<std::size_t>(best)];
    Vec3 aim_point = target.aim_point;

    // Optional lead: push the aim point along the target's velocity.
    if (options.prediction) {
        const auto velocity = vise::game::Entity(game, target.ped).speed_vector(false);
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