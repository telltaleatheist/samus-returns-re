#include "game/behavior/goto_behaviors.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/behavior/status_names.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/ai_navigation.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;

constinit CClass CGotoTargetAction::s_class = a_class<CGotoTargetAction, CGotoAction>("CGotoTargetAction");
constinit CClass CGotoSpawnPointAction::s_class = a_class<CGotoSpawnPointAction, CGotoAction>("CGotoSpawnPointAction");
constinit CClass CGotoBlcPosAction::s_class = a_class<CGotoBlcPosAction, CGotoAction>("CGotoBlcPosAction");

namespace {
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }

CAINavigationComponent* navigation_for(const CEntity* entity) { return ai_of(entity) ? navigation_of(*entity) : nullptr; }

NavigationOrder order_to(const Vector3& place, float how_much) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    order.place = place;
    return order;
}
NavigationOrder order_of(float how_much) {           // without a place: it goes on to the one that it has
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.how_much = how_much;
    return order;
}
}  // namespace

void CGotoTargetAction::declare(Declare<CGotoTargetAction>& d) {
    using C = CGotoTargetAction;
    d.field<&C::m_looks_along>("m_bUpdateViewDirection", true);
    d.field<&C::m_offset>("m_vOffset", {0, 0, 0});
    d.field<&C::m_offset_name>("m_sOffset", "");
    d.field<&C::m_keeps_off>("m_bClampOffset", true);
    d.choice<&C::m_when_there, kStatusChoices>("m_eReturnStatusOnDestinationReached", "Success");
    d.field<&C::m_stays_within>("m_fMaxDestinationDistance", 200.0f);
    d.field<&C::m_there_within>("m_fMinDestinationDistance", 10.0f);
    d.field<&C::m_keeps_x>("m_bLockXPos", false);
    d.field<&C::m_keeps_y>("m_bLockYPos", true);
    d.field<&C::m_speed>("m_fSpeedModifier", 1.0f);
}
void CGotoSpawnPointAction::declare(Declare<CGotoSpawnPointAction>& d) {
    d.field<&CGotoSpawnPointAction::m_looks_along>("m_bUpdateViewDirection", true);
    d.choice<&CGotoSpawnPointAction::m_when_there, kStatusChoices>("m_eReturnStatusOnDestinationReached", "Success");
}
void CGotoBlcPosAction::declare(Declare<CGotoBlcPosAction>& d) {
    using C = CGotoBlcPosAction;
    d.field<&C::m_looks>("m_bUpdateViewDirection", true);
    d.field<&C::m_looks_to_player>("m_bLookToPlayer", false);
    d.field<&C::m_place>("m_sPropName", "");
    d.field<&C::m_there_within>("m_fArriveDist", 25.0f);
    d.field<&C::m_offset>("m_vOffset", {0, 0, 0});
    d.field<&C::m_offset_name>("m_sOffset", "");
    d.field<&C::m_speed>("m_fSpeed", 1.0f);
    d.field<&C::m_speed_name>("m_sSpeed", "");
}

void CGotoTargetAction::begin() {
    constexpr int32_t kNone = 0x3C23D70A;            // 0.01, compared as whole numbers; from 0x00280C38
    m_is_there = false;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target) return;
    m_was_at = m_entity->place.place();
    m_to_side = m_offset;
    if (!m_offset_name.empty()) {
        Vector3 more{0, 0, 0};
        find_place(m_entity, m_offset_name, &more);
        m_to_side = plus(m_to_side, more);
    }
    if (m_keeps_off) {
        const float far = canonical(std::sqrt(dot(m_to_side, m_to_side))), both = canonical(m_entity->mC0 + target->mC0);
        if (plane::whole(far) <= kNone) m_to_side = {both, 0, 0};
        else if (both > far) m_to_side = times(times(m_to_side, canonical(1.0f / far)), both);
    }
    if (CAIComponent* const ai = ai_of(m_entity)) ai->m_speed_factor = m_speed;
}

BehaviorStatus CGotoTargetAction::run(float) {
    constexpr float kHardly = 0x1.a36e2ep-14f;       // 0.0001, from 0x002805B0
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    if (!target || !navigation) return kFailed;
    m_from_target = m_to_side;
    const Vector3 here = m_entity->place.place(), there = target->place.place(), way = minus(there, here);
    const Vector3 toward = times(way, canonical(1.0f / canonical(canonical(std::sqrt(dot(way, way))) + kHardly)));
    if (dot(toward, {-1.0f, 0, 0}) > 0) m_from_target.x = -m_from_target.x;
    const Vector3 goal{m_keeps_x ? here.x : canonical(there.x + m_from_target.x), m_keeps_y ? here.y : canonical(there.y + m_from_target.y), here.z};
    const float within = m_is_there ? m_stays_within : m_there_within;
    const Vector3 left = minus(goal, here);
    const bool is_there = canonical(within * within) >= dot(left, left) || dot(left, minus(goal, m_was_at)) < 0;   // or it has gone past it
    NavigationOrder order = order_to(goal, is_there ? 0.0f : 1.0f);
    if (m_looks_along && !is_there) order.look = Vector3{there.x < here.x ? -1.0f : 1.0f, 0, 0};
    navigation->order(order, true);
    m_was_at = m_entity->place.place();
    m_is_there = is_there;
    return is_there ? m_when_there : kRunning;
}

void CGotoTargetAction::ends(BehaviorStatus) {
    CAIComponent* const ai = ai_of(m_entity);
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (CAINavigationComponent* const navigation = navigation_for(m_entity); target && navigation) {
        const Vector3 here = m_entity->place.place();
        navigation->order(order_to({canonical(target->place.place().x + m_from_target.x), here.y, here.z}, 0), true);
    }
    if (ai) ai->m_speed_factor = 1.0f;
}

void CGotoSpawnPointAction::begin() {
    m_is_there = false;
    if (!m_entity) return;
    const CEntity* const target = target_of(*m_entity);
    const CSpawnPointComponent* const point = point_of(*m_entity);
    const Vector3 here = m_entity->place.place();
    if (CAINavigationComponent* const navigation = navigation_for(m_entity); navigation && target && point) {
        NavigationOrder order = order_to({point->entity->place.place().x, here.y, here.z}, 1.0f);
        order.look = Vector3{target->place.place().x < here.x ? -1.0f : 1.0f, 0, 0};
        navigation->order(order, false);
    }
    m_was_at = here;
}

BehaviorStatus CGotoSpawnPointAction::run(float) {
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    const NavigationMode* const mode = navigation ? navigation->mode() : nullptr;
    if (!mode || mode->m_kind != NavigationOrder::Kind::kStand) return kFailed;
    const Vector3 goal = mode->m_place, here = m_entity->place.place(), left = minus(goal, here);
    const float within = m_is_there ? m_stays_within : m_there_within;
    m_is_there = canonical(within * within) >= dot(left, left) || dot(left, minus(goal, m_was_at)) < 0;   // or it has gone past it
    m_was_at = here;
    navigation->order(order_of(m_is_there ? 0.0f : 1.0f), false);
    return m_is_there ? m_when_there : kRunning;
}

void CGotoSpawnPointAction::ends(BehaviorStatus) {
    if (CAINavigationComponent* const navigation = navigation_for(m_entity)) navigation->order(order_of(0), false);
}

void CGotoBlcPosAction::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CGotoBlcPosAction::begin() {
    m_stopped = false;
    if (CEnemyMovement* const moves = enemy_movement_of(m_entity)) listen_to(moves);
}

BehaviorStatus CGotoBlcPosAction::run(float) {
    CAINavigationComponent* const navigation = navigation_for(m_entity);
    if (m_stopped || !navigation) return kFailed;
    const Vector3 here = m_entity->place.place();
    Vector3 goal = here;
    if (!find_place(m_entity, m_place, &goal)) return kFailed;
    goal = plus(goal, m_offset);
    if (!m_offset_name.empty()) {
        Vector3 more{0, 0, 0};
        find_place(m_entity, m_offset_name, &more);
        goal = plus(goal, more);
    }
    float side = 1.0f;
    if (!m_looks_to_player) {
        if (crt::le_or_nan(goal.x, here.x)) side = -1.0f;
    } else if (const CEntity* const target = target_of(*m_entity)) {
        const float off = canonical(target->place.place().x - here.x);
        side = off > 0 ? 1.0f : off < 0 ? -1.0f : 0.0f;
    }
    float speed = m_speed;
    if (!m_speed_name.empty()) find_number(m_entity, m_speed_name, &speed);
    NavigationOrder order = order_to(goal, speed);
    if (m_looks) order.look = Vector3{side, 0, 0};
    navigation->order(order, true);
    const Vector3 now = m_entity->place.place(), left{canonical(goal.x - now.x), canonical(goal.y - now.y), 0};
    return dot(left, left) < canonical(m_there_within * m_there_within) ? kSuccess : kRunning;
}

// It is to stand where its target is, which with no speed moves nothing.
void CGotoBlcPosAction::ends(BehaviorStatus) {
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (CAINavigationComponent* const navigation = navigation_for(m_entity); target && navigation) navigation->order(order_to(target->place.place(), 0), true);
    if (enemy_movement_of(m_entity)) listen_to(nullptr);
}

}  // namespace msr::game
