// Samus takes the ring of the Diggernaut of Area 7: what the tests of its last stage and of its death share.
#pragma once
#include "diggernaut_in_play.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "game/camera/diggernaut_camera.h"
#include "game/graphics/held_effect.h"
#include "game/math/vector2.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/fx_component.h"

namespace {

constexpr float kSixth = std::numbers::pi_v<float> / 3;

int left_of(const DiggernautRing::Part& ring) { return int(std::ranges::count(ring.m_there, true)); }

const CManicMinerBotStunCameraCtrl* its_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera ? dynamic_cast<const CManicMinerBotStunCameraCtrl*>(camera->first()) : nullptr;
}

const CBombMovement* its_bomb(const Machine& it) {
    const auto& drawn = it.ai->m_ring.m_bombs;
    return drawn.empty() ? nullptr : dynamic_cast<const CBombMovement*>(drawn.back()->way(Way::kMovement));
}

struct Seen {
    bool camera = false, close = false, rests = false, marks = false, goes_round = false, rides = false;
    uint32_t drawn = 0, lost = 0;
};
Seen seen;

// As the Spider Ball she takes hold of the ring at the highest of its contacts that are left, and goes round with it. Whenever it is about to come to rest where one of the small ring's stands behind it, she lays a bomb, until so many
// are left. Then she only rides.
[[maybe_unused]] void bombs_at_ring(const Machine& it, uint32_t since, int until) {
    keeps_her_well();
    const DiggernautRing& ring = it.ai->m_ring;
    if (!is_ball()) return press(since % 16 < 8 ? std::vector{kDown} : kNone);
    static uint32_t before = 0, put_there = 0, fires_at = 0;
    static int had = 3, at = 0;
    if (since < put_there) put_there = fires_at = 0;
    const auto turned_by = [](const Vector3& way, float by) { return turned(Vector2{way.x, way.y}, by); };
    const Vector3 middle = ring.m_big.m_at;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her().way(Way::kMovement));
    const bool rides = ball && ball->moves_as == BallWay::kRidesAlong, is_left = left_of(ring.m_big) > until;
    seen.rides |= rides;
    if ((!rides || (is_left && !ring.m_big.m_there[at])) && since >= put_there + 20) {
        at = 0;
        for (int i = 1; i < 3; ++i)
            if (!ring.m_big.m_there[at] || (ring.m_big.m_there[i] && ring.m_big.m_toward[i].y > ring.m_big.m_toward[at].y)) at = i;
        put_there = since;
    }
    if (const Vector3& way = ring.m_big.m_toward[at]; since < put_there + 4) her().put_at({middle.x + 262 * way.x, middle.y + 262 * way.y, here().z});
    const float to_rest = ring.m_rests_for > 0 ? 9.0f : kSixth - std::fmod(ring.m_angle, kSixth);
    if (rides && is_left && ring.m_big.m_there[at] && to_rest < 0.14f + 0.04f * float(first_number) && since > fires_at + 30) {
        const Vector2 there = turned_by(ring.m_big.m_toward[at], -to_rest);
        for (int i = 0; i < 3; ++i)
            if (const Vector2 behind = turned_by(ring.m_small.m_toward[i], to_rest); ring.m_small.m_there[i] && there.x * behind.x + there.y * behind.y > 0.94f) fires_at = since;
    }
    std::vector<SDL_Scancode> keys;
    if (since > put_there + 2) keys.push_back(kFreely);   // the Spider Ball's
    if (fires_at && since < fires_at + 6) keys.push_back(kFires);
    press(keys);
    if (const uint32_t now = uint32_t(ring.m_bombs.size()); now != before) {
        if (now > before) {
            const Vector3 its = ring.m_bombs.back()->place.place();
            if (seen.drawn++ == 0) std::printf("  a bomb is drawn in, %.0f from the middle\n", std::hypot(double(its.x - ring.m_big.m_at.x), double(its.y - ring.m_big.m_at.y))), save("ring_bomb");
        }
        before = now;
    }
    if (const CBombMovement* const bomb = its_bomb(it); bomb && bomb->m_rides) seen.goes_round = true;
    if (const int now = left_of(ring.m_big); now != had) {
        ++seen.lost, had = now;
        std::printf("  a contact is lost after %u steps, %d and %d are left\n", since, left_of(ring.m_small), now);
        save("ring_contact_" + std::to_string(now));
    }
}

[[maybe_unused]] void look_at(const Machine& it, uint32_t since) {
    const DiggernautRing& ring = it.ai->m_ring;
    if (its_camera() && !std::exchange(seen.camera, true)) std::printf("  its camera after %u steps\n", since);
    if (seen.camera && its_camera() && its_camera()->m_share == 1) seen.close = true;
    static float before = 0;
    if (ring.m_angle != before && ring.m_rests_for > 0) seen.rests = true;
    before = ring.m_angle;
    if (const CFXComponent* const effects = dynamic_cast<const CFXComponent*>(it.own->way(Way::kFX)))
        for (const CFXComponent::Kept& each : effects->m_kept)
            if (each.m_name == StringId("headbombup") && each.m_effect->m_object.m_on) seen.marks = true;
}

}  // namespace
