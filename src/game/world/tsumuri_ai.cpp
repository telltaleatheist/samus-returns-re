#include "game/world/tsumuri_ai.h"

#include <memory>
#include <optional>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/player_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CTsumuriRamAttack::s_class = a_class<CTsumuriRamAttack, CRamAttack>("CTsumuriRamAttack");
constinit CClass CCharClassTsumuriAIComponent::s_class = a_class<CCharClassTsumuriAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassTsumuriAIComponent");
constinit CClass CTsumuriAIComponent::s_class = a_class<CTsumuriAIComponent, CBehaviorTreeAIComponent>("CTsumuriAIComponent");

void CTsumuriRamAttack::has_hurt(CEntity&, CEntity&, Hit&) {
    static constexpr const char* kBack = "attackramrecoil";
    if (m_entity->way(Way::kAnimation) && !plays_action(*m_entity, kBack)) start_action(*m_entity, kBack, 8);
}

void CCharClassTsumuriAIComponent::declare(Declare<CCharClassTsumuriAIComponent>& d) {
    using C = CCharClassTsumuriAIComponent;
    d.field<&C::m_trail_length>("m_fAcidDroolAttackLength", 5000.0f);
    d.property<&C::m_trail_between>("m_fAcidDroolAttackFXSeparation", 50.0f);
    d.property<&C::m_trail_lasts>("m_fAcidDroolAttackDisapTime", 3.0f);
    d.property<&C::m_trail_goes_at>("m_fAcidDroolAttackDisapSpeed", 100.0f);
    d.field<&C::m_sight_x>("m_fLOSTargetOffsetX", 0.0f);
    d.field<&C::m_sight_y>("m_fLOSTargetOffsetY", 0.0f);
}

void CCharClassTsumuriAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_chooses_ahead = true;
}

ElectrifiedReaction CCharClassTsumuriAIComponent::reaction_to_armor(const Hit& hit) const {
    static const StringId kElectricity("electrify");
    return hit.m_by_collider && hit.m_by_collider->m_name == kElectricity ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

void CCharClassTsumuriAIComponent::add_attacks() {
    const auto add = [this](CCharClassTsumuriAcidDroolAttack& to, const char* name, bool looks_away) {
        to.m_name = StringId(name);
        to.m_action = StringId("scared");
        to.m_flying = CCharClassAttack::Flying::kNot;
        to.m_after_begin = 1.0f;
        to.m_sight = Sight::kFrontAndBack;
        to.m_reaches_target = false;
        to.m_length = m_trail_length, to.m_lasts = m_trail_lasts, to.m_goes_at = m_trail_goes_at;
        to.m_least_distance = -1.0f, to.m_most_distance = 500.0f;
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        preset->m_least_pause = preset->m_most_pause = 0.5f;
        preset->m_looks_to_target = !looks_away;
        if (looks_away) preset->m_looks_away = true;
        preset->m_near = preset->m_medium = preset->m_far = 1.0f;
        to.add_preset(std::move(preset));
    };
    add(m_drool, "ACID_DROOL", false);
    add(m_scared, "TROLL_ACID_DROOL", true);
    m_scared.m_reached_for = 1.5f;
}

Struck CCharClassTsumuriAIComponent::struck(const CEntity& own) const { return is_frozen(own) ? m_struck_frozen : Struck::kPushed; }

void CTsumuriAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassTsumuriAIComponent*>(its);
    m_attacks.append(&m_drool);
    m_drool.take_settings(own ? &own->m_drool : nullptr);
    m_attacks.append(&m_scared);
    m_scared.take_settings(own ? &own->m_scared : nullptr);
}

void CTsumuriAIComponent::renew() {
    CBehaviorTreeAIComponent::renew();
    m_has_trail = false;
}

void CTsumuriAIComponent::put_away() {
    CBehaviorTreeAIComponent::put_away();
    m_has_trail = false;
}

void CTsumuriAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kMovement));
    if (!moves || !moves->shape()) return;
    m_sees = sees(Sight::kFrontAndBack);
    m_sees_for = m_sees ? canonical(m_sees_for + delta) : 0;
}

void CTsumuriAIComponent::pushed(CEntity& by) {
    CBehaviorTreeAIComponent::pushed(by);
    keep_side(*this);
}

void CTsumuriAIComponent::armor_pushes(CEntity& by, float seconds, float damage, const Touch& touch) {
    CBehaviorTreeAIComponent::armor_pushes(by, seconds, damage, touch);
    keep_side(*this);
}

HitResult CTsumuriAIComponent::met_hit(Hit& hit) {
    constexpr uint32_t kGoesIn = kMissile | kSuperMissile | kBomb | kPowerBomb | kWeaponBoost | kEnergyShield | kPlasmaBeam;
    constexpr uint32_t kFromInside = 0xBE9EB852;     // -0.31, compared as bits; from 0x00371964
    static const StringId kShell("protection");
    const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit);
    if (hit.m_kinds == kSpiderImpulse && m_own && m_own->m_dies_of_spider_boost) return HitResult::kNothing;
    if (answer != HitResult::kNothing) return answer;
    if (is_frozen(*entity) || !entity->way(Way::kCollision) || !hit.m_touched || hit.m_touched->m_name != kShell) return HitResult::kNothing;
    if (hit.m_kinds & kChargeBeam && entity->way(Way::kAnimation) && action_has(*entity, "Crazy")) return HitResult::kNothing;
    if (hit.m_kinds & kGoesIn) return HitResult::kNothing;
    if (!(hit.m_contact.m_says & Contact::kNormal)) return HitResult::kNoHarm;
    const Vector3 up = msr::turned(Vector3{0, 1, 0}, entity->place.angles());
    const Vector3& away = hit.m_contact.m_normal;
    const float along = canonical(canonical(canonical(up.x * away.x) + canonical(up.y * away.y)) + canonical(up.z * away.z));
    return uint32_t(plane::whole(along)) > kFromInside ? HitResult::kNothing : HitResult::kNoHarm;
}

float CTsumuriAIComponent::path_distance(bool only_ahead, bool unreached_too) const {
    constexpr float kFarthest = 0x1.fffffep127f;
    CEntity* const target = target_of(*entity);
    if (!target || (!m_reached && !unreached_too) || !entity->way(Way::kMovement) || m_path.lines() == 0) return kFarthest;
    float high = target->mCC.y;
    if (const auto* const hers = dynamic_cast<const CPlayerMovement*>(target->way(Way::kPlayerMovement)); hers && hers->m_hittable) {
        if (hers->m_hittable->m_bounds_are_old) hers->m_hittable->find_bounds();
        high = canonical(hers->m_hittable->m_bounds.most.y - hers->m_hittable->m_bounds.least.y);
    }
    Vector2 there = plane::xy(target->place.place()), other = there;
    if (const auto* const hers = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)); hers && hers->kept_touch.m_collider) {
        there = plane::xy(hers->kept_touch.m_contact.m_at);
        other = {there.x, canonical(there.y + high)};
    } else {
        other.y = canonical(canonical(canonical(high * 0.5f) - entity->mD8) + there.y);
    }
    const Vector2 middle = plane::xy(entity->place.place());
    GroundPath::OnLine to, to_other, from;
    Vector2 to_at{0, 0}, other_at{0, 0}, from_at = middle;
    to.line = m_path.nearest(there, &to.share, &to_at);
    from.line = m_path.nearest(middle, &from.share, &from_at);
    to_other.line = m_path.nearest(other, &to_other.share, &other_at);
    if (from.line < 0) return kFarthest;             // FIX (A): for a place that is a NaN the original reads before the path
    const GroundPath::Line line = m_path.line(uint32_t(from.line));
    const Vector3 looks = msr::turned(Vector3{0, 0, 1}, entity->place.angles());
    const bool onward = 0 <= plane::dot(plane::minus(line.to, line.from), plane::xy(looks));
    const auto nearer = [&](bool way) {
        const float a = m_path.along(from, from_at, to, to_at, way), b = m_path.along(from, from_at, to_other, other_at, way);
        return a < b ? a : b;
    };
    const float ahead = nearer(onward);
    if (only_ahead) return ahead;
    const float behind = nearer(!onward);
    return ahead <= behind ? ahead : -behind;
}

}  // namespace msr::game
