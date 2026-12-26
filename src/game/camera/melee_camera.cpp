#include "game/camera/melee_camera.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/attack_turns.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr float kPi = 0x1.921fb6p+1f, kHalfTurnInverse = 0x1.6c16c2p-8f, kPiInverse = 0x1.45f306p-2f;
constexpr float kWidthByHeight = 1.6666666f;         // @ 0x001B2650

// Every creature acts again, but one whose model is out of play; and those without a turn choose. Left out: that nobody acts any more. @ 0x0026CDA8
void turn_ai_on() {
    g_game->m_ai_is_on = true;
    for (CEntity* const each : game_entities().m_stepped.m_entities) {
        const CComponent* const model = each->way(Way::kModelUpdater);
        if (model && !model->enabled()) continue;
        if (CComponent* const ai = each->way(Way::kAI)) ai->enable(true);
    }
    attack_turns().choose();
}

// What the two take up along one axis.
struct Extent {
    float least, most;
    void take(float at) {
        if (crt::ge_or_nan(least, at)) least = at;
        if (crt::le_or_nan(most, at)) most = at;
    }
};

// Nearer by a share that is the greater the farther it is.
float nearer(float from, float to, float by) {
    const float share = canonical(std::fabs(canonical(from - to)) * by);
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    if (share < 0) return from;
    return canonical(canonical(canonical(1.0f - share) * from) + canonical(to * share));
}

}  // namespace

constinit CClass CSynchronizedBlockCameraCtrl::s_class = a_class<CSynchronizedBlockCameraCtrl, CCameraBoundaryCtrl>("CSynchronizedBlockCameraCtrl");
constinit CClass CMeleeCameraCtrl::s_class = a_class<CMeleeCameraCtrl, CSynchronizedBlockCameraCtrl>("CMeleeCameraCtrl");

void CSynchronizedBlockCameraCtrl::begin(CameraObject& camera) {
    m_time_is_up = false;
    m_looks_along = camera.m_object.m_view->m_ahead;
    if (!m_shake.empty()) shake_camera(m_shake, m_shakes_along);
    if (m_slow_for > 0) {
        g_game->ease_speed(1.0f, 0);
        g_game->ease_speed_for(m_slow_speed, m_slow_for, m_slow_curve);
    }
    if (CEntity* const player = game_entities().m_player.get()) {
        m_began_at = player->place.place().x;
        m_faced = player->place.angles();
    }
    CCameraCtrl::begin(camera);
}

void CSynchronizedBlockCameraCtrl::end() {
    CCameraCtrl::end();
    if (!m_shake.empty()) stop_shaking_camera(m_shake), m_shake = StringId();
    if (m_slow_for > 0) {
        g_game->ease_speed(1.0f, 0);
        m_slow_for = m_slow_speed = 0;
        m_slow_curve = StringId();
    }
    turn_ai_on();
    m_ahead = m_behind = {};
    m_time_left = m_least_distance = -1.0f;
}

void CSynchronizedBlockCameraCtrl::step(float delta) {
    CCameraBoundaryCtrl::step(delta);
    if (!(m_time_left > 0)) return;
    m_time_left = canonical(m_time_left - delta);
    if (m_time_left > 0) return;
    m_time_left = 0;
    m_time_is_up = true;
}

bool CSynchronizedBlockCameraCtrl::is_over() const {
    if (!m_enabled || m_time_is_up) return true;
    CEntity* const player = game_entities().m_player.get();
    if (!player) return false;
    const float faces = player->place.angles().y, at = player->place.place().x;
    return (m_faced.y > 0 && faces < 0 && m_began_at > at) || (m_faced.y < 0 && faces > 0 && m_began_at < at);
}

void CSynchronizedBlockCameraCtrl::start_over() {
    m_offset = {0, 0, 0};
    if (CEntity* const player = game_entities().m_player.get()) m_followed = m_wants_to_follow = player->place.place();
    m_distance = m_least_distance;
}

Vector3 CSynchronizedBlockCameraCtrl::eye_offset() const { return {m_offset.x, m_offset.y, canonical(m_distance + m_offset.z)}; }

// Left out: of one with the part "INTERPOLATION", which isn't ported, it takes that part's place (0x0019B350).
void CSynchronizedBlockCameraCtrl::look_for() {
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    const Vector3 at = player->place.place();
    const bool left = player->place.angles().y < 0;
    const Room &low = left ? m_ahead : m_behind, &high = left ? m_behind : m_ahead;
    const float middle = canonical(player->mD8 + at.y), wide = canonical(player->mCC.x * 0.5f), tall = canonical(player->mCC.y * 0.5f);
    Extent across{canonical(canonical(at.x - wide) - low.across), canonical(canonical(at.x + wide) + high.across)};
    Extent up{canonical(canonical(middle - tall) - low.up), canonical(canonical(middle + tall) + high.up)};
    if (CEntity* const other = m_other.get()) {
        const Vector3 its = other->place.place();
        const float its_middle = canonical(other->mD8 + its.y), its_wide = canonical(other->mCC.x * 0.5f), its_tall = canonical(other->mCC.y * 0.5f);
        across.take(canonical(its.x + its_wide)), across.take(canonical(its.x - its_wide));
        up.take(canonical(its_middle + its_tall)), up.take(canonical(its_middle - its_tall));
    }
    const float half = canonical(canonical(canonical(m_part->m_field * kPi) * kHalfTurnInverse) * 0.5f);
    const float for_width = canonical(canonical(canonical(across.most - across.least) * 0.5f) / crt::f32_tan(half));
    const float down = field_down(canonical(canonical(half * 180.0f) * kPiInverse), kWidthByHeight);
    const float for_height = canonical(canonical(canonical(up.most - up.least) * 0.5f) / crt::f32_tan(canonical(canonical(down * kPi) * kHalfTurnInverse)));
    m_wants_distance = crt::le_or_nan(for_width, for_height) ? for_height : for_width;
    if (m_least_distance >= 0 && m_least_distance > m_wants_distance) m_wants_distance = m_least_distance;
    m_wanted.direction = m_looks_along;
    const auto off = [](const Extent& its, float from) { return canonical(canonical(canonical(its.least + its.most) * 0.5f) - from); };
    m_offset = {off(across, at.x), off(up, at.y), off({at.z, at.z}, at.z)};   // how deep the other is doesn't count
    m_wants_to_follow = at;
    m_wanted.depth = wanted_depth();
}

void CSynchronizedBlockCameraCtrl::come_nearer(float delta, bool jumps) {
    CCameraBoundaryCtrl::come_nearer(delta, jumps);
    const float by = canonical(delta * 1000.0f);
    m_followed = {nearer(m_followed.x, m_wants_to_follow.x, by), nearer(m_followed.y, m_wants_to_follow.y, by), nearer(m_followed.z, m_wants_to_follow.z, by)};
    m_distance = nearer(m_distance, m_wants_distance, by);
}

void CMeleeCameraCtrl::end() {
    CSynchronizedBlockCameraCtrl::end();
    m_no_shot = true;
}

// Left out: a switch of the gun that nothing turns on (its +0xD8), with which it isn't over either.
bool CMeleeCameraCtrl::is_over() const {
    if (CSynchronizedBlockCameraCtrl::is_over()) return true;
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return false;
    const auto* const aim = dynamic_cast<const CAimComponent*>(player->way(game::Way::kAim));
    if (!aim) return true;
    if (aim->m_state != AimState::kLocked) return player->way(game::Way::kAnimation) && !action_has(*player, "Melee Camera Allowed");
    const auto* const gun = dynamic_cast<const CGunComponent*>(player->way(game::Way::kGun));
    return m_no_shot && gun && !gun->m_charge_stays;
}

}  // namespace msr::game
