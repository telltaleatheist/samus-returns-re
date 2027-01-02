#include "game/behavior/gamma_behaviors.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/behavior/node_values.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/entity.h"
#include "game/world/gamma_ai.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CGammaIsFrozenCondition::s_class = a_class<CGammaIsFrozenCondition, CBaseCondition>("CGammaIsFrozenCondition");
constinit CClass CGammaWantsFleeCondition::s_class = a_class<CGammaWantsFleeCondition, CBaseCondition>("CGammaWantsFleeCondition");
constinit CClass CGammaWantsGotoValveCondition::s_class = a_class<CGammaWantsGotoValveCondition, CBaseCondition>("CGammaWantsGotoValveCondition");
constinit CClass CGenerateNavigablePathAction::s_class = a_class<CGenerateNavigablePathAction, CBaseAction>("CGenerateNavigablePathAction");
constinit CClass CChaseTargetAction::s_class = a_class<CChaseTargetAction, CGotoAction>("CChaseTargetAction");
constinit CClass CGammaChaseTargetAction::s_class = a_class<CGammaChaseTargetAction, CChaseTargetAction>("CGammaChaseTargetAction");
constinit CClass CGammaFleeAction::s_class = a_class<CGammaFleeAction, CBaseAction>("CGammaFleeAction");
constinit CClass CGammaGotoValveAction::s_class = a_class<CGammaGotoValveAction, CBaseAction>("CGammaGotoValveAction");
constinit CClass CGammaWantsUnfrozenAction::s_class = a_class<CGammaWantsUnfrozenAction, CBaseAction>("CGammaWantsUnfrozenAction");

void CGenerateNavigablePathAction::declare(Declare<CGenerateNavigablePathAction>& d) { d.field<&CGenerateNavigablePathAction::m_updates_look>("m_bUpdateViewDirection", true); }

void CChaseTargetAction::declare(Declare<CChaseTargetAction>& d) {
    using C = CChaseTargetAction;
    d.field<&C::m_least>("m_fMinDistance", -1.0f);
    d.field<&C::m_most>("m_fMaxDistance", -1.0f);
    d.field<&C::m_keeps_look>("m_bMaintainViewDirOnReached", false);
    d.field<&C::m_goes_anyway>("m_bIgnoreTargetAccesible", false);
    d.field<&C::m_lets_jump_over>("m_bAllowTargetToJumpOver", true);
    d.field<&C::m_stands_before_end>("m_fMovingToIdleLimitsOffset", 100.0f);
}

static CGammaAIComponent* gamma_of(const CEntity* entity) { return entity ? dynamic_cast<CGammaAIComponent*>(entity->way(Way::kAI)) : nullptr; }

bool CGammaIsFrozenCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_is_frozen;
}

bool CGammaWantsFleeCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_wants_to_flee;
}

bool CGammaWantsGotoValveCondition::holds() const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    return ai && ai->m_wants_a_valve;
}

BehaviorStatus CGenerateNavigablePathAction::run(float) {
    auto* const ai = m_entity ? dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (ai && ai->own()) ai->find_path_along_ground();
    return BehaviorStatus::kSuccess;
}

namespace {

NavigationOrder to_stand(float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    return order;
}

Vector3 beside(const Vector3& place, const Vector3& way, float far) {
    return {canonical(place.x + canonical(way.x * far)), canonical(place.y + canonical(way.y * far)), canonical(place.z + canonical(way.z * far))};
}

float half_width(const CEntity& entity) {
    auto* const moves = dynamic_cast<CCharacterMovement*>(entity.way(Way::kMovement));
    const Collider* const its = moves ? moves->collider() : nullptr;
    if (!its || !its->m_shape) return 0;
    const Bounds3 box = its->m_shape->box(its->m_shape->m_place);
    return canonical(canonical(box.most.x - box.least.x) * 0.5f);
}

bool is_none(float x) { return plane::near(x, 0, 0.001f); }

}  // namespace

void CChaseTargetAction::find_distances(CAIComponent& ai, const CAttack* attack) {
    if (!ai.own()) return;
    float least = 0, most = 0;
    ai.own()->chase_distances(*m_entity, &least, &most);
    const auto by_class = [&] {
        m_goes_least = m_least >= 0 ? m_least : least;
        m_goes_most = m_most >= 0 ? m_most : most;
    };
    by_class();
    if (!attack) return;
    attack->distances(ai.m_preset, &m_goes_least, &m_goes_most);
    if (m_goes_least < 0 && m_goes_most < 0) by_class();
}

void CChaseTargetAction::begin() {
    m_time = 0;
    m_does = Does::kStands;
    m_how_much = 0;
    m_look = m_goal = {0, 0, 0};
    if (CAIComponent* const ai = m_entity ? ai_of(m_entity) : nullptr) find_distances(*ai, ai->m_chosen);
}

// She is over a line of its path.
bool CChaseTargetAction::jumps_over(const CAIComponent& ai, const CEntity& target) const {
    const auto* const hers = dynamic_cast<const CMovementComponent*>(target.way(Way::kMovement));
    if (!hers || !hers->in_air) return false;
    const auto* const own = m_entity->way(Way::kMovement);
    const auto* const its = own ? dynamic_cast<const CCharacterMovement*>(own) : nullptr;
    const float mine = its ? half_width(*m_entity) : 0, other = half_width(target), half = mine > 0 && other > 0 ? canonical(mine + other) : 0;
    const Vector2 there = plane::xy(target.place.place());
    for (uint32_t i = 0; i < ai.m_path.lines(); ++i) {
        const GroundPath::Line line = ai.m_path.line(i);
        Vector2 from = plane::minus(there, line.from);
        if (const float length = canonical(std::sqrt(canonical(plane::dot(from, from)))); length != 0) from = {canonical(from.x * canonical(1.0f / length)), canonical(from.y * canonical(1.0f / length))};
        const float up = plane::dot(plane::left_of(plane::minus(line.to, line.from)), from);
        if (up > 0 && line.from.x <= canonical(there.x + half) && canonical(there.x - half) <= line.to.x) return true;
    }
    return false;
}

BehaviorStatus CChaseTargetAction::run(float delta) {
    using enum BehaviorStatus;
    m_time = canonical(m_time + delta);
    CAIComponent* const ai = m_entity ? ai_of(m_entity) : nullptr;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!ai || !ai->own() || !target || !m_entity->way(Way::kAnimation)) return kRunning;   // FIX (A): without actions the original reads through null
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(m_entity->way(Way::kAIAttack));
    const CAttack* const attack = part && part->m_attack ? part->m_attack : ai->m_chosen;
    const Vector3 there = target->place.place(), here = m_entity->place.place();
    const float apart = canonical(there.x - here.x), far = std::fabs(apart);
    const auto change = [this](Does what) { m_does = what, m_time = 0; };
    if (action_has(*m_entity, "Turn")) {
        if (m_does != Does::kTurns) change(Does::kTurns);
    } else if (m_does == Does::kTurns) {
        change(Does::kStands);
    }
    find_distances(*ai, attack);

    const bool reaches = m_goes_anyway || ai->m_reached || jumps_over(*ai, *target);
    float off = 0;
    if (reaches) {
        if (m_goes_least >= 0 && m_goes_most >= 0) off = canonical(m_goes_least + canonical(canonical(m_goes_most - m_goes_least) * 0.5f));
        else if (m_goes_least >= 0) off = canonical(m_entity->mC0 + m_goes_least);
        else if (m_goes_most >= 0) off = canonical(m_goes_most - m_entity->mC0);
    }
    const Vector3 goal{canonical(there.x - (m_entity->place.angles().y > 0 ? off : -off)), here.y, there.z};
    const float way = canonical(apart * canonical(1.0f / canonical(far + 0.0001f)));

    if (m_does == Does::kStands) {
        const bool goes = reaches ? (m_goes_most >= 0 && m_goes_most < far) || (m_goes_least >= 0 && m_goes_least > far) : canonical(m_near * 2.0f) < far;
        if (goes) change(Does::kGoes);
    }
    float goes = 0, how_much = 0;
    if (m_does == Does::kGoes) {
        how_much = 1.0f;
        const float most = attack ? m_goes_most : canonical(m_near + off), least = attack ? m_goes_least : canonical(off - m_near);
        float before = m_stands_before_end;
        if (before > 0 && most >= 0 && least >= 0 && canonical(before * 3.0f) > canonical(most - least)) before = canonical(canonical(most - least) * 0.33f);
        if (most >= 0 && canonical(most - before) < far) goes = way;
        else if (least >= 0 && canonical(least + before) > far) goes = -way;
        else change(Does::kStands);

        // She jumps over it toward where it goes: it waits.
        const bool turns_back = (way > 0 && goal.x < here.x) || (way < 0 && goal.x > here.x);
        const auto* const hers = m_lets_jump_over && turns_back ? dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)) : nullptr;
        if (hers && hers->in_air && ((way > 0 && hers->real_speed.x < 0) || (way < 0 && hers->real_speed.x > 0))) {
            how_much = 0;
            if (m_goes_least <= far && far <= m_goes_most && m_does != Does::kStands) change(Does::kStands);
        }
    }
    const auto* const moves = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    Vector3 look{way, 0, 0};
    if (is_none(way) || (m_keeps_look && !reaches && is_none(goes) && is_none(how_much))) look = moves ? moves->look : Vector3{0, 0, 0};
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) {
        NavigationOrder order = to_stand(how_much);
        order.look = look;
        order.place = goal;
        navigation->order(order, true);
        m_goal = goal;
        m_how_much = how_much;
        m_look = look;
    }
    return kRunning;
}

void CChaseTargetAction::ends(BehaviorStatus) {
    CAINavigationComponent* const navigation = m_entity && ai_of(m_entity) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return;
    NavigationOrder order = to_stand(0);
    order.place = m_entity->place.place();
    navigation->order(order, true);
}

BehaviorStatus CGammaChaseTargetAction::run(float delta) {
    using Climb = CGammaAIComponent::Climb;
    const BehaviorStatus how = CChaseTargetAction::run(delta);
    CGammaAIComponent* const ai = gamma_of(m_entity);
    CAINavigationComponent* const navigation = ai && how == BehaviorStatus::kRunning && target_of(*m_entity) ? navigation_of(*m_entity) : nullptr;
    if (!navigation) return how;
    const Vector3 here = m_entity->place.place(), way{m_goal.x < here.x ? -1.0f : 1.0f, 0, 0};
    float off = 500.0f;
    NavigationOrder order = to_stand(0);
    switch (ai->climb(way, &off)) {
        case Climb::kClimbs: order.place = here; break;
        case Climb::kTooNear:
            order.how_much = 1.0f;
            order.place = beside(here, way, -off);
            break;
        case Climb::kAtWall:
        case Climb::kCannot: break;
        default: {
            const float x = canonical(m_goal.x - here.x), y = canonical(m_goal.y - here.y), z = canonical(m_goal.z - here.z);
            if (!(canonical(off * off) < canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) return how;
            order.how_much.reset();
            order.place = beside(here, way, off);
        }
    }
    navigation->order(order, false);
    return how;
}

// Enters its first state too: 0x0027D3D0.
void CGammaFleeAction::begin() {
    m_goes_on = true;
    m_climbs = 0;
    m_does = Does::kFlees;
    if (!m_entity) return;
    m_from = m_entity->place.place();
    if (const CEntity* const target = target_of(*m_entity)) m_way = {m_from.x < target->place.place().x ? -1.0f : 1.0f, 0, 0};
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    if (!ai || !ai->own()) return;
    const int32_t least = ai->settings().m_flees_least_climbs, most = ai->settings().m_flees_most_climbs;
    m_most_climbs = least == most ? least : least + (crt::random() & 0x7FFF) % (most - least);
}

bool CGammaFleeAction::flee(CGammaAIComponent& ai) {
    using Climb = CGammaAIComponent::Climb;
    constexpr float kFar = 465.0f, kInMiddle = 25.0f;
    const CEntity* const target = target_of(*m_entity);
    if (!target || !m_entity->way(Way::kAnimation)) return false;
    const Vector3 here = m_entity->place.place();
    const bool sees = ai.m_reached && ai.m_sees_target;
    const float away = target->place.place().x > here.x ? -1.0f : 1.0f;
    const float x = canonical(m_from.x - here.x), y = canonical(m_from.y - here.y);
    bool is_there = sees && !(plane::near(away, m_way.x, 0.001f) && is_none(m_way.y) && is_none(m_way.z));   // she got past it
    if (!is_there) is_there = sees && ai.settings().m_flees_most < canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));

    float off = 500.0f, how_much = 1.0f;
    Climb climb = Climb::kNothing;
    if (!is_there) {
        climb = ai.climb(m_way, &off);
        if (climb == Climb::kClimbs) ++m_climbs, how_much = 0;
        if (climb == Climb::kAtWall || climb == Climb::kCannot) how_much = 0, is_there = true, m_goes_on = false;
    }
    const bool climbs = action_has(*m_entity, "Climbing");
    if (!climbs && !is_there && (m_climbs >= m_most_climbs || climb == Climb::kNotYetAtWall)) {
        const float right = ai.free_way(1.0f), left = ai.free_way(-1.0f);
        is_there = plane::near(right, left, kInMiddle) || (plane::whole(right) > plane::whole(kFar) && plane::whole(left) > plane::whole(kFar));
    }
    if (is_there) return true;
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) {
        NavigationOrder order = to_stand(climbs ? 0 : how_much);
        order.look = m_way;
        order.place = beside(here, m_way, climb == Climb::kTooNear ? -off : off);
        navigation->order(order, true);
    }
    return false;
}

// Its states: it flees (0x0027D4F8); it stands and thaws (0x0027DA44, 0x0027DBBC); it goes back (0x0027DAC4), and that ends it.
BehaviorStatus CGammaFleeAction::run(float) {
    CGammaAIComponent* const ai = gamma_of(m_entity);
    if (!ai || !ai->own()) return BehaviorStatus::kRunning;
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (m_does == Does::kFlees && flee(*ai)) {
        m_does = Does::kThaws;
        ai->thaw_in(ai->settings().m_thaws_for_fleeing, false);
    }
    if (m_does == Does::kThaws) {
        NavigationOrder order = to_stand(0);
        order.look = m_way;
        order.place = m_entity->place.place();
        if (navigation) navigation->order(order, true);
        if (!ai->m_is_frozen) m_does = Does::kGoesBack;
    }
    if (m_does != Does::kGoesBack) return BehaviorStatus::kRunning;
    if (navigation && target_of(*m_entity) && m_entity->way(Way::kAnimation)) {
        NavigationOrder order = to_stand(0);
        order.look = Vector3{-m_way.x, -m_way.y, -m_way.z};
        order.place = m_entity->place.place();
        navigation->order(order, true);
    }
    return BehaviorStatus::kSuccess;
}

void CGammaFleeAction::ends(BehaviorStatus) { m_does = Does::kNothing; }

void CGammaGotoValveAction::hold(bool holds) const {
    if (CAnimationComponent* const animation = animation_of(*m_entity)) animation->hold(holds);
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    CAnimationComponent* const its = ai && ai->valve() ? animation_of(*ai->valve()) : nullptr;
    if (its) its->hold(holds);
}

void CGammaGotoValveAction::begin() {
    m_waits = false, m_waited = 0;
    if (CGammaAIComponent* const ai = gamma_of(m_entity)) ai->choose_valve(true);
}

void CGammaGotoValveAction::happened(int16_t kind, NamedValues*) {
    const CGammaAIComponent* const ai = kind == 24 && !is_partly_on_screen(*m_entity) ? gamma_of(m_entity) : nullptr;
    if (!ai || !ai->own()) return;
    m_waits = true, m_waited = 0;
    hold(true);
}

BehaviorStatus CGammaGotoValveAction::run(float delta) {
    using Climb = CGammaAIComponent::Climb;
    CGammaAIComponent* const ai = gamma_of(m_entity);
    if (!ai || !ai->valve()) return BehaviorStatus::kFailed;
    if (!ai->own()) return BehaviorStatus::kRunning;
    if (m_waits) {
        m_waited = canonical(m_waited + delta);
        const float waits_for = ai->settings().m_valve_waits_for;
        if ((waits_for >= 0 && waits_for <= m_waited) || (m_entity->way(Way::kModelUpdater) && is_partly_on_screen(*m_entity))) {
            m_waits = false, m_waited = 0;
            hold(false);
        }
    }
    if (!target_of(*m_entity) || !m_entity->way(Way::kAnimation)) return BehaviorStatus::kRunning;
    const Vector3 here = m_entity->place.place(), way{ai->valve()->place.place().x < here.x ? -1.0f : 1.0f, 0, 0};
    float off = 500.0f;
    const Climb climb = ai->climb(way, &off);
    const bool stands = climb == Climb::kClimbs || climb == Climb::kAtWall || climb == Climb::kCannot || action_has(*m_entity, "Climbing");
    if (CAINavigationComponent* const navigation = navigation_of(*m_entity)) {
        NavigationOrder order = to_stand(stands ? 0.0f : 1.0f);
        order.look = way;
        order.place = beside(here, way, climb == Climb::kTooNear ? -off : off);
        navigation->order(order, true);
    }
    return BehaviorStatus::kRunning;
}

// The valve is let go before it could be held no longer: it stays as it was.
void CGammaGotoValveAction::ends(BehaviorStatus) {
    CGammaAIComponent* const ai = gamma_of(m_entity);
    if (ai) ai->choose_valve(false);
    if (!std::exchange(m_waits, false)) return;
    m_waited = 0;
    hold(false);
    if (ai) ai->went_in();
}

void CGammaWantsUnfrozenAction::begin() {
    if (CGammaAIComponent* const ai = gamma_of(m_entity)) ai->thaw_in(1.0f, false);
}

}  // namespace msr::game
