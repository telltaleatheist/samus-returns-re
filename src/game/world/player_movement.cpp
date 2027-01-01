#include "game/world/player_movement.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/held_player.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_shapes.h"
#include "game/world/smart_object.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

static Matrix level_place(const Vector3& place) { return place_and_scale(place, {1, 1, 1}); }   // @ 0x001D0108

constinit CClass CPlayerMovement::s_class = an_abstract_class<CPlayerMovement, CCharacterMovement>("CPlayerMovement");

// @ 0x002DD0C8, 0x002DD1D0
void CPlayerMovement::declare(Declare<CPlayerMovement>& d) {
    using C = CPlayerMovement;
    d.read_only<&C::stick_is_forced>("m_bForcedAnalogInput");
    d.field<&C::m_impact_x>("m_fImpactImpulseX", 700.0f);
    d.field<&C::m_impact_y>("m_fImpactImpulseY", 1700.0f);
    d.field<&C::m_impact_air_y>("m_fImpactAirImpulseY", 1200.0f);
    d.field<&C::m_hard_impact_x>("m_fImpactHardImpulseX", 2000.0f);
    d.field<&C::m_hard_impact_y>("m_fImpactHardImpulseY", 3400.0f);
    d.field<&C::m_hard_impact_air_y>("m_fImpactHardAirImpulseY", 2400.0f);
    d.function<&C::set_run_enabled>("SetRunEnabled");
    d.function<&C::force_stick>("StartForcedAnalogInput");
    d.function<&C::free_stick>("StopForcedAnalogInput");
}

// From spikes that stand higher than they do: down, at 0.3 of the speed.
Vector3 CPlayerMovement::impact(const Vector3& angles, const Hit& hit) const {
    static const StringId kTrigger("collidertrigger");
    float x = m_impact_x, up = m_impact_y, air_up = m_impact_air_y;
    const auto halfway = [](float from, float to) { return canonical(from + canonical(canonical(to - from) * 0.5f)); };
    switch (hit.m_strength) {
        case 1: x = halfway(x, m_hard_impact_x), up = halfway(up, m_hard_impact_y), air_up = halfway(air_up, m_hard_impact_air_y); break;
        case 2: x = m_hard_impact_x, up = m_hard_impact_y, air_up = m_hard_impact_air_y; break;
        case 3: x = canonical(m_hard_impact_x * 1.5f), up = canonical(m_hard_impact_y * 1.5f), air_up = canonical(m_hard_impact_air_y * 1.5f); break;
    }
    if ((hit.m_by ? angles.y : entity->place.angles().y) > 0) x = -x;
    float y = in_air ? air_up : up;
    if (hit.m_by && hit.m_kinds & kSpikes && hit.m_by->actor_class && hit.m_by->actor_class->name == kTrigger && hit.m_by->place.place().y > entity->place.place().y) y = canonical(y * -0.3f);
    return {x, y, 0};
}

void CPlayerMovement::start() {
    CCharacterMovement::start();
    stop(true);
}

void CPlayerMovement::step(float delta) {
    CCharacterMovement::step(delta);
    choose_hittable();
}

void CPlayerMovement::choose_hittable() {
    if (!m_hittable) m_hittable = hittable_collider();
}

void CPlayerMovement::take_step(float delta) {
    CCharacterMovement::take_step(delta);
    if (g_level_shapes && m220 > 0) m220 = canonical(m220 - delta), m220 = 0 < m220 ? m220 : 0;
}

void CPlayerMovement::begins_to_play(CEntity* before) {
    renew();
    const auto* const other = before ? dynamic_cast<const CPlayerMovement*>(before->way(Way::kMovement)) : nullptr;
    if (!other) return;
    m_uses = other->m_uses;
    smart_object = other->smart_object;
    seconds_in_air = other->seconds_in_air;
    seconds_on_ground = other->seconds_on_ground;
}

void CPlayerMovement::blown_by_wind(StepFrame& frame, float delta, bool stops) {
    const float seconds = wind_blows_for();
    if (seconds < 0) return;
    const bool against = speed.x < 0 || frame.carried.x < 0;
    if (speed.x < 0 && stops) speed.x = 0;
    if (frame.carried.x < 0) frame.carried.x = 0;
    float strong = canonical(1.0f - canonical(canonical(2.0f - std::min(seconds, 2.0f)) * 0.5f));
    if (!stops || against) strong = canonical(strong * 0.7f);
    float by = canonical(canonical(strong * 400.0f) * delta);
    if (frame.carried.x > 0) by = canonical(by * 0.5f);
    frame.carried.x = canonical(frame.carried.x + by);
}

void CPlayerMovement::stand_on(const Collider* which) {
    static const StringId kSmartObject("SMARTOBJECT");
    CEntity* const whose = which && which->m_part ? which->m_part->entity : nullptr;
    CComponent* const part = whose ? whose->part(kSmartObject) : nullptr;
    if (!part || !is_a(*part, &CSmartObjectComponent::s_class)) return;
    m_uses = EntityHandle(whose);
    static_cast<CSmartObjectComponent*>(part)->stood_on(*which);
}

// The original knows seven more (5, 9, 10, 40, 118, 137 and 154, 0x00344918), and no action of the actor files has one.
void CPlayerMovement::happened(int16_t kind) {
    static const StringId kSmartObject("SMARTOBJECT");
    if (kind != 33 && kind != 37 && kind != 89) return;
    const CEntity* const whose = m_uses.get();
    CComponent* const part = whose ? whose->part(kSmartObject) : nullptr;
    if (!part || !is_a(*part, &CSmartObjectComponent::s_class)) return;
    auto& object = static_cast<CSmartObjectComponent&>(*part);
    kind == 33 ? object.player_is_ready() : kind == 37 ? object.player_uses_it() : object.ride_begins();
}

void CPlayerMovement::stop(bool starts_action) {
    CCharacterMovement::stop(starts_action);
    if (CInterpolationComponent* const its = interpolation_of(*entity)) its->m_how = CInterpolationComponent::How::kBetweenSteps;
    m220 = 0;
    m_stick_x = m_stick_y = 0;
    free_stick();
    if (CAnimationComponent* const its = animation_of(*entity); starts_action && its) its->set_default(StringId("relax"));
}

void CPlayerMovement::player_is_reset(Blackboard&) { stop(true); }

void CPlayerMovement::level_changed() {
    enable(true);
    stop(true);
}

StickNow CPlayerMovement::stick_now() const {
    if (m_stick_is_forced) return {m_stick.x, m_stick.y, canonical(std::sqrt(m_stick.x * m_stick.x + m_stick.y * m_stick.y))};
    const auto* const its = dynamic_cast<const PlayerStick*>(entity->way(Way::kInput));
    return its ? its->stick() : StickNow{};
}

void CPlayerMovement::use_collider(Collider* to) {
    constexpr uint16_t kHers = kCharacterPlayer | kBreakableTileBlocker;
    Collider* const before = collider();
    if (before == to) return;
    if (before) before->set_layers(before->m_layers & ~kHers);
    m_usual = to;
    if (to) to->set_layers(to->m_layers | kHers);            // FIX (A): the original writes through null
}

void CPlayerMovement::ground_changed() {
    CCharacterMovement::ground_changed();
    if (on_ground) landed();
}

bool CPlayerMovement::cannot_steer() const { return m220 > 0 || action_has(*entity, "Ignore Air Movement"); }

bool CPlayerMovement::gives_way(const Touch& touch, Block** which) const {
    const Vector3 &at = touch.m_contact.m_at, from = entity->place.place();
    const Vector3 toward{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    Block* const block = find_block(touch, &toward);
    if (!block || block->m_kind != BlockKind::kWeight || whole(g_time_speed) < whole(1.0f)) return false;
    if (which) *which = block;
    return std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) <= 0xB4000000 && whole(touch.m_contact.m_toward.y) <= 0x34000000;
}

void CPlayerMovement::drop(float seconds) {
    if (on_ground) on_ground = false, ground_changed();
    leave_ground();
    seconds_in_air = seconds;
}

// Past an edge without a gap she goes on falling a little to that side.
// It has just left the ground, or it gives way, and as far off as it is wide there is more of it, at the same height, on which it could stand.
bool CPlayerMovement::is_over_gap() {
    if (!gives_way(ground) && (!ground.m_collider || whole(seconds_in_air) > whole(0.1f) || on_ground)) return false;
    Collider* const usual = usual_collider();
    if (!usual || !usual->m_shape) return false;
    const Vector2 way{canonical(real_speed.x * 0.25f), canonical(canonical(real_speed.y + -10.0f) * 0.25f)};
    const float squared = plane::dot(way, way);
    if (whole(squared) <= 0x34000000) return false;
    const float by = canonical(1.0f / std::sqrt(squared)), across = canonical(way.x * by);
    const Vector2 back = plane::times({across, canonical(way.y * by)}, 15.0f);
    const Vector3 at = entity->place.place();
    ShortTouchList touches;
    Space& space = g_level_shapes->m_space;
    if (!space.test_way(stopping_too, *usual->m_shape, level_place({canonical(at.x - back.x), canonical(at.y - back.y), at.z}), plane::plus(way, back), &touches)) return false;
    for (const Touch& each : std::span(touches.m_touches.data(), touches.m_count)) {
        const Vector3 &there = each.m_contact.m_at, &here = ground.m_contact.m_at;
        if (std::bit_cast<uint32_t>(canonical(each.m_contact.m_normal.y)) >= 0xB4000000) continue;   // it faces down
        if (Block* under = nullptr; !in_air && gives_way(ground, &under) && !action_has(*entity, "Climbing")) {
            drop(0x1.9999bap-4f);                    // 0.1 and a little: too late for a jump
            g_level_blocks->stand_on(*under);
            return true;
        }
        const float x = std::abs(canonical(here.x - there.x)), y = std::abs(canonical(here.y - there.y));
        if (whole(x) <= whole(60.0f) || whole(x) >= whole(140.0f) || whole(y) >= whole(5.0f)) continue;
        const Bounds3 box = usual->m_shape->box(usual->m_shape->m_place);
        const float half = canonical(5.0f + canonical(canonical(box.most.x - box.least.x) * 0.5f));
        const Vector3 stands{canonical(there.x + canonical((across < 0 ? 1.0f : -1.0f) * half)), there.y, there.z};
        if (!space.test_shape(stopping_too, *usual->m_shape, level_place(stands), nullptr)) return true;
    }
    return false;
}

static Matrix whole_place(const Collider& of) { return of.m_shape ? product(of.m_place, of.m_shape->m_place) : of.m_place; }   // @ 0x001FDFD0

float CPlayerMovement::turn_of(const Collider& of) {
    const Matrix place = whole_place(of);
    return crt::f32_atan2(place.rows[1][1], place.rows[0][1]);
}

void CPlayerMovement::see_if_ground_turns() {
    const Collider* const on = kept_touch.m_collider.get();
    const bool turns = on && on->m_layers & kRotating;
    if (turns != m_ground_turns && on) m_ground_angle = turn_of(*on);
    m_ground_turns = turns;
}

float CPlayerMovement::turn_with_ground(float seconds) {
    const Collider* const on = kept_touch.m_collider.get();
    if (!on) return 0;
    const float now = turn_of(*on), turned = canonical(now - m_ground_angle);
    m_ground_angle = now;
    if (!on->m_shape || on->m_shape->kind() != ShapeKind::kCircle) return 0;   // FIX (A): without a shape the original reads through null
    const Contact& contact = kept_touch.m_contact;
    const float radius = m_ground_radius = static_cast<const CircleShape&>(*on->m_shape).m_radius;
    const float angle = canonical(crt::f32_atan2(contact.m_normal.y, contact.m_normal.x) + turned), each = canonical(1.0f / seconds);
    const Matrix place = whole_place(*on);
    const auto speed_to = [&](int row, float away, float from) {      // where it touches has gone there
        return canonical(canonical(canonical(place.rows[row][3] + canonical(away * radius)) - from) * each);
    };
    more_speed = {speed_to(0, crt::f32_cos(angle), contact.m_at.x), speed_to(1, crt::f32_sin(angle), contact.m_at.y), speed_to(2, 0, contact.m_at.z)};
    return turned;
}

Collider* CPlayerMovement::hittable_collider() {
    CCollisionComponent* const its = colliders();
    return its ? its->find_marked(kHittablePlayer) : nullptr;
}

}  // namespace msr::game
