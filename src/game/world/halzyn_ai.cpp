#include "game/world/halzyn_ai.h"

#include <cmath>
#include <memory>
#include <numbers>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassHalzynStompAttack::s_class = a_class<CCharClassHalzynStompAttack, CCharClassAttack>("CCharClassHalzynStompAttack");
constinit CClass CHalzynStompAttack::s_class = a_class<CHalzynStompAttack, CAttack>("CHalzynStompAttack");
constinit CClass CCharClassHalzynAIComponent::s_class = a_class<CCharClassHalzynAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassHalzynAIComponent");
constinit CClass CHalzynAIComponent::s_class = a_class<CHalzynAIComponent, CBehaviorTreeAIComponent>("CHalzynAIComponent");

namespace {

Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float length(const Vector3& way) { return canonical(std::sqrt(dot(way, way))); }

// About 1 long.
Vector3 direction(const Vector3& way) {
    const float share = canonical(1.0f / canonical(length(way) + 0x1.a36e2ep-14f));   // 0.0001
    return {canonical(way.x * share), canonical(way.y * share), canonical(way.z * share)};
}

const CEntity* player() { return game_entities().m_player.get(); }

bool holds_on(const CEntity& her) {
    const CComponent* const moves = her.way(Way::kMovement);
    if (const auto* const ball = dynamic_cast<const CMorphBallMovement*>(moves); ball && ball->moves_as == BallWay::kHolds) return true;
    const auto* const samus = dynamic_cast<const CSamusMovement*>(moves);
    return samus && action_has(her, "Hang") && !samus->hangs_by_grapple();
}

}  // namespace

void CHalzynStompAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassHalzynStompAttack*>(its);
}

void CHalzynStompAttack::begins() {
    m_entity->place.take_angles({0, std::numbers::pi_v<float> / 2, 0});
    m_entity->was_turned = true;
    m_from = m_entity->place.place();
    m_goes_back = false;
}

void CHalzynStompAttack::go_back() {
    CAINavigationComponent* const navigation = m_entity->way(Way::kAI) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = 1.0f;
    order.place = m_from;
    navigation->order(order, false);
    m_goes_back = true;
}

void CHalzynStompAttack::step(float) {
    const float far = length(minus(m_entity->place.place(), m_from));
    if (m_goes_back) {
        if (plane::whole(far) <= plane::whole(10.0f)) start_action(*m_entity, "relax", kAgain);
        return;
    }
    if (!m_its_own || !(0 <= m_its_own->m_most && m_its_own->m_most <= far)) return;   // FIX (A): without settings of its kind the original reads through null
    start_action(*m_entity, m_its_own->m_stop.c_str());
    go_back();
}

// The camera shakes the same way for both; the Spider Ball stays where it is.
void CHalzynStompAttack::met(CEntity& own, const Touch& touch) {
    if (!m_its_own) return;                          // FIX (A): as in step()
    const float up = touch.m_contact.m_normal.y;
    if (m_its_own->m_is_down ? !(up > 0) : !(up < 0)) return;
    start_action(own, m_its_own->m_end.c_str());
    if (own.way(Way::kAI)) shake_camera(StringId("HALZYN_STOMP_SHAKE"), {0, 1, 0});
}

bool CHalzynStompAttack::may_go_down(const CEntity& target) const {
    const Vector3 here = m_entity->place.place(), there = target.place.place();
    if (!(here.y > there.y)) return false;
    if (std::fabs(canonical(here.x - there.x)) <= m_its_own->m_reach) return true;
    const auto* const ai = dynamic_cast<const CHalzynAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->target_is_past_end();
}

// Up it goes also when she comes toward it, no faster upward or downward than aside, and will have come near enough by then.
bool CHalzynStompAttack::may_go_up(const CEntity& target) const {
    constexpr int32_t kHalf = 0x3F000000;            // 0.5, compared as whole numbers
    const Vector3 here = m_entity->place.place(), there = target.place.place();
    if (!holds_on(target) || !(here.y < there.y)) return false;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(target.way(Way::kMovement));
    const Vector3 speed = moves->real_speed, goes = direction(speed);
    if (plane::whole(std::fabs(goes.y)) < kHalf && plane::whole(dot(goes, direction(minus(here, there)))) >= kHalf) {
        const auto* const ai = dynamic_cast<const CHalzynAIComponent*>(m_entity->way(Way::kAI));
        if (ai && -m_its_own->m_estimated <= ai->estimate(there, speed)) return true;   // FIX (A): without an AI of its kind the original reads near null
    }
    return std::fabs(canonical(here.x - there.x)) <= m_its_own->m_reach;
}

// FIX (A): not without a player or settings, which the original reads through null.
bool CHalzynStompAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const target = player();
    if (!target || !m_its_own || !(m_its_own->m_is_down ? may_go_down(*target) : may_go_up(*target))) return false;
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->sees(Sight::kPosition);
}

void CCharClassHalzynAIComponent::declare(Declare<CCharClassHalzynAIComponent>& d) {
    using C = CCharClassHalzynAIComponent;
    d.field<&C::m_farthest_stomp>("m_fMaxDistanceStomp", -1.0f);
    d.field<&C::m_reach>("m_fMinDistanceInPath", 100.0f);
    d.field<&C::m_least_height>("m_fMinVerticalDistance", 0.0f);
    d.field<&C::m_estimated>("m_fMinEstimatedDistance", 50.0f);
}

// Left out: +0x5C, which is set too and which nothing ported asks.
void CCharClassHalzynAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

void CCharClassHalzynAIComponent::add_attacks() {
    const auto set_up = [this](CCharClassHalzynStompAttack& attack, const char* name, const char* begin, const char* end, const char* stop) -> CAttackPreset_Default& {
        attack.m_name = StringId(name);
        attack.m_action = StringId(begin);
        attack.m_flying = CCharClassAttack::Flying::kOnly;
        attack.m_after_2C8 = 0.5f;
        attack.m_end = StringId(end);
        attack.m_stop = StringId(stop);
        attack.m_reach = m_reach;
        attack.m_estimated = m_estimated;
        attack.m_least_distance = -1.0f;
        attack.m_most = 1000.0f;
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        preset->m_looks_to_target = false;
        preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
        CAttackPreset_Default& its = *preset;
        attack.add_preset(std::move(preset));
        return its;
    };
    CAttackPreset_Default& down = set_up(m_down, "STOMP_DOWN", "attackfallinit", "attackfallend", "attackfallstop");
    m_down.m_is_down = true;
    down.m_least_pause = 0.7f, down.m_most_pause = 1.0f;
    CAttackPreset_Default& up = set_up(m_up, "STOMP_UP", "attacktopinit", "attacktopend", "attacktopstop");
    up.m_least_pause = 0, up.m_most_pause = 0.4f;
}

bool CCharClassHalzynAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    static const StringId kBody("body");
    if (is_frozen(own) || hit.m_kinds == kSpiderImpulse) return false;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    if (!colliders || !hit.m_touched) return true;
    if (colliders->kind_of(*hit.m_touched) == kBody || hit.m_kinds & (kMissile | kSuperMissile)) return false;
    if (hit.m_kinds & kChargeBeam && action_has(own, "Crazy")) return false;
    return !(hit.m_kinds & (kWeaponBoost | kEnergyShield | kPlasmaBeam));
}

void CHalzynAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassHalzynAIComponent*>(its);
    m_attacks.append(&m_down);
    m_down.take_settings(own ? &own->m_down : nullptr);
    m_attacks.append(&m_up);
    m_up.take_settings(own ? &own->m_up : nullptr);
}

// FIX (A): all 0 without the actions, or without a part for them, where the original reads through null.
void CHalzynAIComponent::pre_begin_play() {
    static const StringId kFullBody("FullBody"), kSpeed("Anim Speed"), kTimes("Speed Multiplier");
    CBehaviorTreeAIComponent::pre_begin_play();
    const CAnimationComponent* const plays = animation_of(*entity);
    const Action* const before = plays ? plays->find_action(kFullBody, StringId("attacktopinit"), false) : nullptr;
    const Action* const goes = before ? plays->find_action(kFullBody, StringId("attacktop"), false) : nullptr;
    if (!goes) return;
    float times = 1.0f;
    if (NamedValues* const its = before->arguments(kSpeed, 0)) its->get_number(kTimes, &times);
    m_seconds_before = canonical(before->seconds / times);
    const auto up = [&](float seconds, const Action* action) {
        const Matrix moves = plays->motion(0, seconds, action, false, true, kMotionPlace);
        return msr::turned(turn_by(entity->place.angles()), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]}).y;
    };
    m_up_before = up(m_seconds_before, before);
    m_up_a_second = canonical(up(goes->seconds, goes) / goes->seconds);
}

bool CHalzynAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

float CHalzynAIComponent::estimate(const Vector3& there, const Vector3& speed) const {
    const Vector3 here = entity->place.place();
    const float seconds = canonical(canonical(canonical(canonical(there.y - here.y) + m_up_before) / m_up_a_second) + m_seconds_before);
    const float past = canonical(canonical(there.x + canonical(speed.x * seconds)) - here.x);
    return speed.x < 0 ? -past : past;
}

bool CHalzynAIComponent::target_is_past_end() const {
    const CEntity* const target = target_of(*entity);
    const LevelPath* const path = target ? choose_path() : nullptr;
    if (!path || path->lines.size() != 1) return false;   // FIX (A): without a path, or with an empty one, the original reads through null
    const Bounds3 its = path->bounds(0);
    const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kMovement));
    const float half = moves ? moves->half_side() : 0, here = entity->place.place().x;
    float least = target->place.place().x, most = least;
    if (const auto* const hers = dynamic_cast<const CPlayerMovement*>(target->way(Way::kPlayerMovement)); hers && hers->m_hittable) {
        if (hers->m_hittable->m_bounds_are_old) hers->m_hittable->find_bounds();
        least = hers->m_hittable->m_bounds.least.x, most = hers->m_hittable->m_bounds.most.x;
    }
    const bool past_left = most > its.least.x && least < canonical(its.least.x - half), past_right = least < its.most.x && most > canonical(its.most.x + half);
    return (past_left || past_right) && canonical(here + half) > least && canonical(here - half) < most;
}

}  // namespace msr::game
