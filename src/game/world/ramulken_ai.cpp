#include "game/world/ramulken_ai.h"

#include <cmath>
#include <memory>
#include <string_view>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRamulkenRushAttack::s_class = a_class<CCharClassRamulkenRushAttack, CCharClassRamAttack>("CCharClassRamulkenRushAttack");
constinit CClass CRamulkenRushAttack::s_class = a_class<CRamulkenRushAttack, CRamAttack>("CRamulkenRushAttack");
constinit CClass CCharClassRamulkenAIComponent::s_class = a_class<CCharClassRamulkenAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassRamulkenAIComponent");
constinit CClass CRamulkenAIComponent::s_class = a_class<CRamulkenAIComponent, CBehaviorTreeAIComponent>("CRamulkenAIComponent");

namespace {

float squared(const Vector3& way) { return canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z)); }
Vector3 between(const Vector3& from, const Vector3& to) { return {canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)}; }

// What it plays when it freezes, and when it thaws.
void freezes_as(const CEntity& own, const char* frozen, const char* thaws) {
    if (CFrozenComponent* const its = frozen_of(own)) its->m_action = StringId(frozen), its->m_thaw_action = StringId(thaws);
}

void stand_at(const CEntity& own, const Vector3& there, std::optional<float> how_much, bool all) {
    CAINavigationComponent* const navigation = navigation_of(own);
    if (!navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    order.place = there;
    navigation->order(order, all);
}

}  // namespace

void CRamulkenRushAttack::take_settings(const CCharClassAttack* its) {
    CRamAttack::take_settings(its);
    if (its) m_its_rush = dynamic_cast<const CCharClassRamulkenRushAttack*>(its);
}

void CRamulkenRushAttack::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_told_by.get())) last->no_longer_tells(*this);
    m_told_by.clear();
    if (!moves) return;
    m_told_by = ObjectRef(moves);
    moves->tells(*this);
}

// FIX (A): without settings of its kind 0; the original reads through null.
float CRamulkenRushAttack::carries() const {
    if (!m_its_rush) return 0;
    return m_left == 1 && m_its_rush->m_rushes > 1 ? m_its_rush->m_goes_last : m_its_rush->m_goes;
}

void CRamulkenRushAttack::end() {
    if (m_is_ending) return;
    m_is_ending = true;
    start_action(*m_entity, "attackend");
}

void CRamulkenRushAttack::begins() {
    CRamAttack::begins();
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kMovement)); moves && m_entity->way(Way::kAI)) {
        listen_to(moves);
        m_moves = ObjectRef(moves);
    }
    freezes_as(*m_entity, "frozenball", "unfreezeball");
    m_left = m_its_rush ? m_its_rush->m_rushes : 0;  // FIX (A): as in carries()
    begin_rush();
}

// Where its path ends sooner, m_to is where it stands now: so the rush is over at the next step.
void CRamulkenRushAttack::begin_rush() {
    const CEnemyMovement* const moves = movement();
    if (place_on_path(carries(), &m_to) && moves) m_at = {moves->walk.m_at.x, moves->walk.m_at.y, 0};
    else m_to = m_at = m_entity->place.place();
    stand_at(*m_entity, m_to, 0.0f, true);
    m_gone = 0;
    m_is_ending = false;
}

void CRamulkenRushAttack::turn_back() {
    static const StringId kSide("fDirX");
    start_action(*m_entity, "attackturn");
    if (CEnemyMovement* const moves = movement()) moves->turn_round();
    auto* const ai = dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI));
    float side;
    if (ai && ai->m_values.get(ai->section(), kSide, &side)) ai->m_values.set(ai->section(), kSide, -side);
    begin_rush();
}

std::optional<float> CRamulkenRushAttack::past_target() const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kMovement));
    const CEntity* const target = moves ? target_of(*m_entity) : nullptr;
    if (!target) return std::nullopt;
    const float past = canonical(m_entity->place.place().x - target->place.place().x);
    return moves->walk.goes_onward() == moves->walk.m_goes_back ? -past : past;
}

bool CRamulkenRushAttack::may_turn_back() const {
    if (!m_its_rush || !(m_its_rush->m_least_before_turn < m_gone)) return false;   // FIX (A): as in carries()
    const std::optional<float> past = past_target();
    return !past || m_its_rush->m_past_before_turn < *past;
}

bool CRamulkenRushAttack::is_there() const {
    constexpr int32_t kNear = 0x441C4000;            // 25, squared, compared as whole numbers
    return carries() < m_gone || plane::whole(squared(between(m_to, m_at))) < kNear;
}

void CRamulkenRushAttack::step(float delta) {
    CRamAttack::step(delta);
    if (m_is_ending || action_has(*m_entity, "Turn")) return;
    const CEnemyMovement* const moves = movement();
    if (!moves) return end();
    const Vector3 at{moves->walk.m_at.x, moves->walk.m_at.y, 0};
    m_gone = canonical(canonical(std::sqrt(squared(between(m_at, at)))) + m_gone);
    m_at = at;
    if (m_left < 2) {
        if (is_there()) end();
        return;
    }
    const std::optional<float> past = past_target();
    if (!(past && *past > 0) && is_there()) return end();
    if (!may_turn_back()) return;
    --m_left;
    turn_back();
}

void CRamulkenRushAttack::stepped(How how) {
    if (how != How::kStopped) return;
    if (m_left < 2) return end();
    --m_left;
    turn_back();
}

void CRamulkenRushAttack::ends() {
    CRamAttack::ends();
    if (m_moves.get()) listen_to(nullptr);
    freezes_as(*m_entity, "frozen", "unfreeze");
    if (auto* const ai = dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI))) ai->m_since_impact = -1.0f;
}

void CRamulkenRushAttack::met_bomb() {
    if (!m_entity->way(Way::kAnimation) || m_is_ending) return;
    start_action(*m_entity, "impactball");
    end();
}

bool CRamulkenRushAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const auto* const ai = m_entity ? dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (!ai) return false;
    AttackAsked its(asked);
    if (its.m_minds_look && m_its_rush && (ai->m_reached ? ai->m_reached_for : 0) > m_its_rush->m_reached_behind) its.m_minds_look = false;   // FIX (A): as in carries()
    return CRamAttack::may_be_chosen(its, number);
}

void CCharClassRamulkenAIComponent::declare(Declare<CCharClassRamulkenAIComponent>& d) {
    using C = CCharClassRamulkenAIComponent;
    d.field<&C::m_goes>("m_fAttackDistance", 500.0f);
    d.field<&C::m_goes_last>("m_fLastAttackDistance", 500.0f);
    d.field<&C::m_after_thrown>("m_fTimeSinceLastMeleeCrazy", 8.0f);
    d.field<&C::m_near_after_thrown>("m_fDistanceToOverrideMeleeTime", -1.0f);
    d.field<&C::m_reached_behind>("m_fMinTimeReachableBehind", 1.5f);
    d.field<&C::m_rushes>("m_iMaxAttacks", 1);
    d.field<&C::m_least_before_turn>("m_fMinDistanceAttacking", 100.0f);
    d.field<&C::m_past_before_turn>("m_fMinDistanceToTarget", 200.0f);
}

void CCharClassRamulkenAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

void CCharClassRamulkenAIComponent::add_attacks() {
    m_rush.m_name = StringId("ROLLING_RUSH");
    m_rush.m_action = StringId("attackinit");
    m_rush.m_flying = CCharClassAttack::Flying::kNot;
    m_rush.m_after_begin = 0.33f;
    m_rush.m_sight = Sight::kPosition;
    m_rush.m_not_at_corners = false;
    m_rush.m_goes = m_goes;
    m_rush.m_goes_last = m_goes_last;
    m_rush.m_after_2C4 = m_after_thrown;
    m_rush.m_near_enough = m_near_after_thrown;
    m_rush.m_reached_behind = m_reached_behind;
    m_rush.m_rushes = m_rushes;
    m_rush.m_least_before_turn = m_least_before_turn;
    m_rush.m_past_before_turn = m_past_before_turn;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 0;
    preset->m_looks_to_target = false;
    m_rush.add_preset(std::move(preset));
}

void CRamulkenAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_rush);
    const auto* const own = dynamic_cast<const CCharClassRamulkenAIComponent*>(its);
    m_rush.take_settings(own ? &own->m_rush : nullptr);
}

HitResult CRamulkenAIComponent::met_hit(Hit& hit) {
    static const StringId kBody("body");
    const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit);
    if (hit.m_kinds == kSpiderImpulse && own() && own()->m_dies_of_spider_boost) return HitResult::kNothing;   // FIX (A): without settings the original reads near null
    if (answer != HitResult::kNothing || is_frozen(*entity)) return answer;
    if (hit.m_kinds & kBomb) {
        const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
        if (auto* const rush = attacks ? dynamic_cast<CRamulkenRushAttack*>(attacks->m_attack) : nullptr) {
            rush->met_bomb();
            return HitResult::kNoHarm;
        }
    }
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (!colliders || !hit.m_touched || colliders->kind_of(*hit.m_touched) == kBody) return HitResult::kNothing;
    if (hit.m_kinds & kChargeBeam && action_has(*entity, "Crazy")) return HitResult::kNothing;
    if (hit.m_kinds & (kWeaponBoost | kEnergyShield | kPlasmaBeam | kMissile | kSuperMissile | kPowerBomb)) return HitResult::kNothing;
    return HitResult::kNoHarm;
}

// FIX (A): not without a player, whom the original reads through null.
void CRamulkenAIComponent::thrown_back(CEntity& by, uint32_t blow) {
    constexpr float kFar = 500.0f;
    CBehaviorTreeAIComponent::thrown_back(by, blow);
    const CEntity* const player = game_entities().m_player.get();
    if (!entity->way(Way::kAnimation) || !player) return;
    const Vector3 her = foot_of(*player), here = entity->place.place();
    const bool to_left = side_away_from({canonical(her.x - here.x), canonical(her.y - here.y)}) == std::string_view("right");
    stand_at(*entity, {canonical(here.x + (to_left ? -kFar : kFar)), here.y, here.z}, std::nullopt, false);
}

}  // namespace msr::game
