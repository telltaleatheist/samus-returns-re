#include "game/camera/camera_controller.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"

namespace msr::game {
namespace {

using crt::canonical;

// As the original asks it: of the bits, so that a NaN without a sign is over 1 and one with a sign isn't.
bool is_one_or_more(float x) { return std::bit_cast<int32_t>(x) >= 0x3F800000; }

Vector3 kept(const Vector3& v) { return {canonical(v.x), canonical(v.y), canonical(v.z)}; }

float between(float share, float from, float to) {
    if (is_one_or_more(share)) return to;
    return share < 0 ? from : canonical((1.0f - share) * from + to * share);
}

}  // namespace

constinit CClass CCameraCtrl::s_class = a_class<CCameraCtrl, CTypedObject>("CCameraCtrl");

// @ 0x0024C670
void CCameraCtrl::declare(Declare<CCameraCtrl>& d) { d.field<&CCameraCtrl::m_enabled>("m_bEnabled", true); }

void CCameraCtrl::set_up(CCameraComponent& of, const StringId& its_name, const Vector3& position, const Vector3& direction) {
    m_part = &of;
    m_name = its_name;
    m_now = m_wanted = {position, direction, of.m_field, of.m_roll, of.m_depth};
    m_seen_field = of.m_field;
}

void CCameraCtrl::stand_as(CameraObject& camera) {
    const CameraView& view = *camera.m_object.m_view;
    m_now = {camera.m_object.place(), view.m_ahead, view.m_field, view.m_roll, view.m44};
}

void CCameraCtrl::place_camera(bool with_field) const {
    SceneCamera& camera = m_camera->m_object;
    camera.set_place(m_now.position);
    camera.look_along(m_now.direction);
    if (with_field) {
        camera.m_view->set_field(m_now.field);
        camera.m_view->m_roll = m_now.roll;
    }
    camera.m_view->set_m44(m_now.depth);
    camera.m_refilled = true;
}

void CCameraCtrl::begin(CameraObject& camera) {
    start_over();
    m_has_camera = true;
    m_camera = &camera;
    m_time = 0;
    stand_as(camera);
    if (m_eases) {
        m_part->wait_for(*this, 1.0f, -1.0f, 0.1f);
        aim(0, false);
        stand_as(camera);
    } else {
        jump();
        if (m_camera) place_camera(true);            // a script that hears of the new sub-area may have begun a cutscene, whose camera has it now
    }
}

void CCameraCtrl::end() {
    m_has_camera = false;
    m_time = 0;
    m_camera = nullptr;
    start_over();
}

void CCameraCtrl::aim(float delta, bool) {
    if (m_part->m_wait > 0) m_part->wait_on(*this, m_own_interp, 2.0f, delta);
    take_field();
}

void CCameraCtrl::take_field() {
    m_wanted.field = m_part->m_field;
    m_wanted.roll = m_part->m_roll;
}

void CCameraCtrl::step(float delta) {
    m_time = canonical(m_time + delta);
    float& since = m_part->m_since_round;
    if (m_pace == kInRounds || m_pace == kByTime) {
        since = canonical(since + delta);
        if (!(m_round > since)) {
            since = m_pace == kInRounds ? canonical(since - m_round) : 0.0f;
            if (m_pace == kInRounds) m_since_round = since;
            aim(delta, false);
        }
    } else {
        aim(delta, false);
    }
    m_share = canonical(m_part->m_current_interp * delta);
    if (m_pace == kInRounds) {
        m_since_round = canonical(canonical(m_since_round + delta) * canonical(1.0f - m_round));
        m_since_round = canonical(m_part->m_current_interp * m_since_round);
        if (std::bit_cast<int32_t>(m_since_round) > 0x3F800000) m_since_round = 1.0f;
        m_share = m_since_round;
    } else if (m_pace == kAtOnce) {
        m_share = 1.0f;
    }
    ease(m_share);
}

void CCameraCtrl::jump() {
    m_time = 0;
    aim(0, true);
    m_now = m_wanted;
}

void CCameraCtrl::ease(float share) {
    m_now.position = kept(along(m_now.position, m_wanted.position, share));
    const Vector3 way = along(m_now.direction, m_wanted.direction, share);
    const float by = canonical(1.0f / canonical(std::sqrt(canonical(way.x * way.x + way.y * way.y + way.z * way.z)) + 0x1.a36e2ep-14f));   // 0.0001
    m_now.direction = {canonical(way.x * by), canonical(way.y * by), canonical(way.z * by)};
    m_now.field = between(share, m_now.field, m_wanted.field);
    m_now.roll = between(share, m_now.roll, m_wanted.roll);
    m_now.depth = between(share, m_now.depth, m_wanted.depth);
}

float CCameraCtrl::wanted_depth() const { return wanted_depth(game_entities().m_player.get(), 500.0f); }

float CCameraCtrl::wanted_depth(const CEntity* whose, float less) const {
    if (!whose) return 1.0f;
    const CEntity* const player = game_entities().m_player.get();
    const float z = player && action_has(*player, "Force Camera Detph Entity Position Zero") ? 0.0f : seen_place(*whose).z;
    const float depth = canonical(std::fabs(z - m_wanted.position.z) - less);
    return crt::le_or_nan(1.0f, depth) ? depth : 1.0f;
}

}  // namespace msr::game
