#include "game/camera/metroid_camera.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/scene_layers.h"
#include "game/math/interpolate.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kMiddle = -28.0f;            // the followed place, from hers
constexpr float kFaces = 150.0f;             // how far it looks ahead
constexpr float kNearly = 0.001f;
constexpr float kNoLift = 1e-05f;

// Where the upper half of Samus aims, an Aim: her node "Top" says so.
uint8_t aims(const CEntity& samus) {
    static const StringId kTop("Top");
    const CAnimationComponent* const its = animation_of(samus);
    const auto* const node = its && its->m_tree ? dynamic_cast<const CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr;
    return node ? node->m_aims : uint8_t(kAimNone);
}

float within(float x, float least, float most) { return x <= least ? least : !(x >= most) ? x : most; }

const CMorphBallMovement* ball_of(const CEntity* player) { return player ? dynamic_cast<const CMorphBallMovement*>(player->way(Way::kMovement)) : nullptr; }

float side(float angle) { return angle > 0 ? kFaces : angle < 0 ? -kFaces : 0.0f; }

// The ball's own place, and a little under Samus's.
Vector3 place_to_follow(const CEntity& player) {
    const Vector3 at = ball_of(&player) ? player.place.place() : seen_place(player);
    return {at.x, ball_of(&player) ? at.y : canonical(at.y + kMiddle), 0};
}

}  // namespace

constinit CClass CMetroidCameraCtrl::s_class = a_class<CMetroidCameraCtrl, CCameraBoundaryCtrl>("CMetroidCameraCtrl");

void CMetroidCameraCtrl::jump_there() { m_now.position = m_wanted.position, m_now.direction = m_wanted.direction; }

void CMetroidCameraCtrl::begin(CameraObject& camera) {
    CCameraCtrl::begin(camera);
    m_now.position = m_wanted.position = camera.m_object.place();
    const auto* const shown = static_cast<const CLogicCamera*>(m_level_camera.get());
    m_distance_before = m_distance = m_now.position.z;
    m_wanted.position.z = m_wants_distance = shown ? shown->min_extra_z_distance : 0x1.a073acp+10f;   // 1665.807
    m_steps_to_jump = 2;
    look_for();
    m_ahead = m_wants_ahead;
    if (camera.m_object.place().z < 500.0f) m_ahead.x = 0;
}

void CMetroidCameraCtrl::end() {
    CCameraCtrl::end();
    m_steps_to_jump = 0;
    m_wants_ahead = m_ahead = {};
}

void CMetroidCameraCtrl::start_over() {
    m_lift_room = kMostLift;
    m_across_speed = m_wants_across_speed = 3.0f;
    m_up_speed = m_wants_up_speed = 20.0f;
    m_height_speed = m_wants_height_speed = 1.0f;
    m_followed_flight = m_followed_ball = false;
    m_steps_to_jump = 0;
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    m_followed = m_wants_to_follow = place_to_follow(*player);
}

void CMetroidCameraCtrl::follow_at_once() {
    m_steps_at_once = 3;
    m_last_at_once = g_clock->seconds_since_start();
    m_wants_ahead = m_ahead = {0, kNoLift, 0};
}

void CMetroidCameraCtrl::step(float delta) {
    CCameraBoundaryCtrl::step(delta);
    if ((m_steps_to_jump && m_region_changed) || m_jumps_next) {
        jump_there();
        m_steps_to_jump = 0;
        m_jumps_next = false;
    } else if (m_steps_to_jump) {
        --m_steps_to_jump;
    }
    if (!m_steps_at_once) return;
    if (!(g_clock->seconds_since_start() - m_last_at_once <= 1.0f)) {
        m_steps_at_once = 0;
        return;
    }
    --m_steps_at_once;
    CCameraBoundaryCtrl::aim(0, true);
    m_now.position = m_wanted.position;
    m_last_at_once = g_clock->seconds_since_start();
}

float CMetroidCameraCtrl::ahead_of(CEntity& samus, float faces, bool hangs) const {
    const CAnimationComponent* const its = animation_of(samus);
    const uint8_t aim = aims(samus);
    if (hangs && its && !(its->m_tree && its->m_tree->plays("hangclimb", false)))
        return aim == kAimFront || aim == kAimFrontUp || action_has(samus, "Hang Shot") ? side(faces) : 0.0f;
    if (aim == kAimFrontUp || aim == kAimFrontDown) return side(faces);
    if (aim == kAimUp || aim == kAimDown) return 0;
    // While she turns round it is neither side.
    constexpr float kQuarter = 0x1.921fb6p+0f, kTurned = 0.1f;
    const float turned = std::fabs(faces);
    return turned - kTurned > kQuarter || turned + kTurned < kQuarter ? 0.0f : side(faces);
}

void CMetroidCameraCtrl::look_for() {
    if (const auto* const shown = static_cast<const CLogicCamera*>(m_level_camera.get())) {
        const float wants = shown->min_extra_z_distance;
        if (m_wants_distance - kNearly > wants || m_wants_distance + kNearly < wants) m_distance_before = m_distance, m_wants_distance = wants;
    }
    CEntity* const player = game_entities().m_player.get();
    if (player) {
        const auto* const movement = dynamic_cast<const CMovementComponent*>(player->way(game::Way::kMovement));
        const auto* const samus = dynamic_cast<const CSamusMovement*>(movement);
        m_wants_to_follow = place_to_follow(*player);
        if (action_has(*player, "Ignore Metroid Camera Offsets")) {
            m_wants_ahead = {};
        } else {
            static const StringId kAim("AIM");
            constexpr float kShare = 0x1.0fee04p-10f;                // 0.00103733, of her speed
            const bool spins = samus && action_has(*player, "Spin Jump"), hangs = samus && action_has(*player, "Hang");
            const bool in_air = samus && samus->in_air;          // FIX (A): the original reads through null without one. docs/fixes.md
            const float across = movement ? canonical(movement->real_speed.x * kShare) : 0.0f, up = movement ? canonical(movement->real_speed.y * kShare) : 0.0f;
            const auto* const hers = dynamic_cast<const CAimComponent*>(player->part(kAim));
            if (hers && (hers->m_state == AimState::kFree || hers->m_state == AimState::kLocked) && action_has(*player, "Analog Aim")) {   // from 0x003366C0
                const float angle = hers->m_free_angle;
                m_wants_ahead.x = canonical(crt::f32_cos(angle) * (crt::lt_or_nan(player->place.angles().y, 0) ? -150.0f : 150.0f));
                m_wants_ahead.lift = canonical(crt::f32_sin(angle) * m_lift_room);
            } else if (player->part(kAim)) {
                // Where she faces or where she goes: the farther of the two, if both are on one side.
                const float goes = canonical((across <= -1.0f ? -1.0f : across < 1.0f ? across : 1.0f) * 450.0f);
                const float ahead = ahead_of(*player, player->place.angles().y, hangs);
                m_wants_ahead.x = ahead > 0 ? (goes > 0 && goes > ahead ? goes : ahead) : goes < 0 && goes < ahead ? goes : ahead;

                const uint8_t aim = !samus || hangs || spins ? uint8_t(kAimNone) : aims(*player);
                m_wants_ahead.lift = aim == kAimUp ? m_lift_room : aim == kAimFrontUp ? m_lift_room * 0.6f : aim == kAimDown ? -m_lift_room : aim == kAimFrontDown ? -m_lift_room * 0.6f : kNoLift;
                if (aim != kAimNone && aim != kAimFront && in_air) m_wants_ahead.lift = m_wants_ahead.lift * 0.8f;
                m_wants_ahead.lift = canonical(m_wants_ahead.lift);
            }
            // Down it looks 180 ahead at most, and up as far, or farther while she jumps again and again in a spin.
            const float height = up <= 0 ? up * 0.7f : up;
            const float ahead = canonical((height <= -1.9f ? -1.9f : height < 1.9f ? height : 1.9f) * 0x1.0d7944p-1f * 180.0f);   // 0.526316
            m_wants_ahead.y = ahead;
            m_wants_up_speed = 20.0f;
            if (spins && samus->space_jumps > 0) {
                const float often = float(samus->space_jumps) * 0.5f, share = often < 1.0f ? often : 1.0f;
                m_wants_ahead.y = canonical(ahead * interpolate(1.0f, 1.6f, share));
                if (up > 0) m_wants_ahead.y = canonical(m_wants_ahead.y * 1.2f);
                m_wants_up_speed = canonical((1.0f - share * 0.6f) * 20.0f);
            }
            if (!in_air) m_wants_ahead.y = 0;
            m_wants_across_speed = 3.0f;
            if (const CMorphBallMovement* const ball = ball_of(player)) {
                look_ahead_of(*ball, across, up);
            } else {
                if (m_followed_ball) m_height_speed = 0.05f;
                m_followed_flight = m_followed_ball = false;
            }
        }
    }
    m_wanted.depth = wanted_depth();
}

// By its speed alone: half as far as Samus, and only down. By the Spider Boost far ahead to all sides, from its first step on at once.
void CMetroidCameraCtrl::look_ahead_of(const CMorphBallMovement& ball, float across, float up) {
    if (!m_followed_ball) m_height_speed = 0.1f;
    m_followed_ball = true;
    m_wants_ahead.lift = kNoLift;
    if (ball.moves_as == BallWay::kFlies) {
        constexpr float kFastest = 0x1.098e22p+2f;                   // 4.1493, 4000 of speed
        const auto ahead = [](float speed) { return canonical(within(speed, -kFastest, kFastest) * 0x1.ed93c4p-3f * 270.5f); };   // 0.241004
        m_wants_ahead.x = ahead(across), m_wants_ahead.y = ahead(up);
        if (!m_followed_flight) m_ahead.x = m_wants_ahead.x, m_ahead.y = m_wants_ahead.y;
        m_followed_flight = true;
        m_wants_across_speed = m_wants_up_speed = 50.0f;
        return;
    }
    if (m_followed_flight) {
        m_wants_ahead.x = m_ahead.x = m_wants_ahead.y = m_ahead.y = 0;
    } else {
        m_wants_ahead.x = canonical(within(across, -1.0f, 1.0f) * 450.0f * 0.5f);
        m_wants_ahead.y = canonical(within(up, -1.9f, 0.0f) * 0x1.0d7944p-1f * 180.0f * 0.5f);   // 0.526316
    }
    m_followed_flight = false;
    if (!ball.in_air) m_wants_ahead.y = 0;
    m_wants_across_speed = 3.0f, m_wants_up_speed = 20.0f;
}

bool CMetroidCameraCtrl::changes_region_fast() const {
    const CMorphBallMovement* const ball = ball_of(game_entities().m_player.get());
    return ball && ball->moves_as == BallWay::kFlies;
}

void CMetroidCameraCtrl::be_there() {
    CCameraBoundaryCtrl::be_there();
    m_across_speed = m_wants_across_speed;
    m_up_speed = m_wants_up_speed;
    m_ahead = m_wants_ahead;
}

void CMetroidCameraCtrl::come_nearer(float delta, bool jumps) {
    CCameraBoundaryCtrl::come_nearer(delta, jumps);
    if (jumps) return be_there();
    const auto go = [](float& x, float to, float share) { x = canonical(interpolate(x, to, share)); };
    const auto off = [](float x, float to) { return std::fabs(x - to); };
    // The farther, the faster.
    go(m_across_speed, m_wants_across_speed, delta * 5.0f);
    go(m_up_speed, m_wants_up_speed, delta * 5.0f);
    go(m_height_speed, m_wants_height_speed, delta * 0.5f);
    go(m_ahead.x, m_wants_ahead.x, (0x1.999998p-2f + off(m_ahead.x, m_wants_ahead.x) * 0x1.234568p-10f * 0.6f) * delta * m_across_speed);   // of 900
    go(m_ahead.lift, m_wants_ahead.lift, (0.7f + off(m_ahead.lift, m_wants_ahead.lift) / (m_lift_room * 2.0f) * 0.3f) * (delta * 3.0f));
    go(m_ahead.y, m_wants_ahead.y, (0x1.999998p-3f + off(m_ahead.y, m_wants_ahead.y) * 0x1.6c16c2p-9f * 0.8f) * delta * m_up_speed);        // of 360
    go(m_followed.x, m_wants_to_follow.x, off(m_followed.x, m_wants_to_follow.x) * delta);
    go(m_followed.y, m_wants_to_follow.y, off(m_followed.y, m_wants_to_follow.y) * delta * m_height_speed);
    go(m_followed.z, m_wants_to_follow.z, off(m_followed.z, m_wants_to_follow.z) * delta);

    // Its distance goes slowly at first and at last.
    const float left = off(m_distance, m_wants_distance), all = off(m_distance_before, m_wants_distance);
    if (!(left - kNearly > 0) || !(all - kNearly > 0)) return;
    const float gone = 1.0f - left / all, share = gone <= 0 ? 0.0f : gone < 1.0f ? gone : 1.0f;
    const float slow = 1.0f - (crt::f32_cos((share - 1.0f) * 0x1.921fb6p+1f) + 1.0f) * 0x1.ccccccp-2f;
    m_distance = canonical(interpolate(m_distance_before, m_wants_distance, share + slow * delta));
}

}  // namespace msr::game
