#include "esp.hpp"
#include "drawing.hpp"
#include "gameplay/natives.hpp"

#include <vise_game.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fast::ui {

using namespace vise::natives;

namespace {

constexpr Color blush{1.f, 0.59f, 0.72f};
constexpr float kPi = 3.14159265f;
constexpr float kDegToRad = kPi / 180.f;

} // namespace

void esp_overlay(const vise_draw_api_v1& api, vise::Host host, const esp::Options& options,
                 const online::State& players) noexcept
{
    if (!options.enabled || !options.players || !players.signed_in || players.count == 0)
        return;
    const float vw = api.viewport_width;
    const float vh = api.viewport_height;
    if (!(vw > 0.f) || !(vh > 0.f))
        return;

    const vise::game::NativeInvoker game(host);
    const auto cam = read_vec3(game, CAMERA::GET_GAMEPLAY_CAM_COORD);
    const auto rot = read_vec3(game, CAMERA::GET_GAMEPLAY_CAM_ROT);
    const auto fov = read_float(game, CAMERA::GET_GAMEPLAY_CAM_FOV);
    if (!cam || !rot || !fov || *fov <= 1.f)
        return;

    // Camera basis from rotation (heading, pitch, roll in degrees). The forward
    // vector matches the aimbot convention: heading 0 looks along +Y.
    const float heading = rot->z * kDegToRad;
    const float pitch = rot->x * kDegToRad;
    const vise::Vec3 forward{-std::sin(heading) * std::cos(pitch), std::cos(heading) * std::cos(pitch),
                             std::sin(pitch)};
    const vise::Vec3 right{std::cos(heading), std::sin(heading), 0.f};
    const vise::Vec3 up{right.y * forward.z - right.z * forward.y,
                        right.z * forward.x - right.x * forward.z,
                        right.x * forward.y - right.y * forward.x};

    const float tangent = std::tan(*fov * kDegToRad * 0.5f);
    const float aspect = vw / vh;
    Drawing d{api, 0.f, 0.f, 1.f, nullptr, false};

    const auto style = static_cast<esp::Style>(options.style);
    for (unsigned i = 0; i < players.count; ++i) {
        const auto& position = players.positions[i];
        const float dx = position[0] - cam->x;
        const float dy = position[1] - cam->y;
        const float dz = position[2] - cam->z;
        const float depth = dx * forward.x + dy * forward.y + dz * forward.z;
        if (depth < 0.2f)
            continue;
        const float side = dx * right.x + dy * right.y + dz * right.z;
        const float lift = dx * up.x + dy * up.y + dz * up.z;
        const float nx = (side / depth) / (tangent * aspect);
        const float ny = (lift / depth) / tangent;
        if (std::fabs(nx) > 1.25f || std::fabs(ny) > 1.25f)
            continue;
        const float sx = (nx * 0.5f + 0.5f) * vw;
        const float sy = (0.5f - ny * 0.5f) * vh;
        const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);

        char tag[8];
        // Label by list position, not slot number: FasterMP stand-ins carry no
        // slot, and the list is already sorted nearest-first.
        std::snprintf(tag, sizeof(tag), "P%d", static_cast<int>(i) + 1);
        char metres[12];
        std::snprintf(metres, sizeof(metres), "%dm", static_cast<int>(distance));

        switch (style) {
        case esp::Style::nova: {
            // House style: blush diamond with slanted ticks and a health rail.
            const float radius = std::clamp(1400.f / depth, 7.f, 42.f);
            d.path({{sx, sy - radius}, {sx + radius, sy}, {sx, sy + radius}, {sx - radius, sy},
                    {sx, sy - radius}},
                   blush, 2);
            d.line(sx - radius - 9.f, sy - 7.f, sx - radius - 3.f, sy + 3.f, blush.alpha(0.8f), 2);
            d.line(sx + radius + 3.f, sy - 3.f, sx + radius + 9.f, sy + 7.f, blush.alpha(0.8f), 2);
            if (options.health) {
                const int health = read_int(game, ENTITY::GET_ENTITY_HEALTH, players.peds[i]).value_or(0);
                const int maximum = read_int(game, ENTITY::GET_ENTITY_MAX_HEALTH, players.peds[i]).value_or(0);
                const float ratio = maximum > 0 ? std::clamp(health / static_cast<float>(maximum), 0.f, 1.f)
                                  : std::clamp(health / 200.f, 0.f, 1.f);
                const float rail = radius * 1.6f;
                const float rail_x = sx - radius - 16.f;
                d.line(rail_x, sy - rail / 2, rail_x, sy + rail / 2, white.alpha(0.25f), 3);
                if (ratio > 0.f)
                    d.line(rail_x, sy + rail / 2, rail_x, sy + rail / 2 - rail * ratio,
                           ratio > 0.35f ? blush : white, 3);
            }
            if (options.tags)
                d.text(tag, sx, sy - radius - 13.f, 13, white, VISE_TEXT_ALIGN_CENTER, Face::strong);
            if (options.distance)
                d.text(metres, sx, sy + radius + 12.f, 12, blush.alpha(0.9f), VISE_TEXT_ALIGN_CENTER,
                       Face::body);
            break;
        }
        case esp::Style::classic: {
            // Plain boxes with a ground line, the look every other menu ships.
            const float half = std::clamp(1600.f / depth, 10.f, 60.f);
            d.frame(sx - half, sy - half, half * 2, half * 2, white.alpha(0.75f));
            d.line(vw / 2, vh, sx, sy + half, white.alpha(0.3f), 1);
            if (options.tags)
                d.text(tag, sx, sy - half - 10.f, 12, white, VISE_TEXT_ALIGN_CENTER, Face::label);
            if (options.distance)
                d.text(metres, sx, sy + half + 10.f, 11, muted, VISE_TEXT_ALIGN_CENTER, Face::body);
            break;
        }
        case esp::Style::ghost:
        default: {
            // Barely-there dots for when you only want a whisper of information.
            d.circle(sx, sy, 3.f, blush.alpha(0.55f));
            if (options.distance)
                d.text(metres, sx, sy + 12.f, 10, muted.alpha(0.7f), VISE_TEXT_ALIGN_CENTER, Face::body);
            break;
        }
        }
    }
}

}