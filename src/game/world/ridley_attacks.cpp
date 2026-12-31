#include "game/world/ridley_attacks.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyAttack::s_class = a_class<CCharClassRidleyAttack, CCharClassAttack>("CCharClassRidleyAttack");
constinit CClass CCharClassRidleyLandingAttack::s_class = a_class<CCharClassRidleyLandingAttack, CCharClassRidleyAttack>("CCharClassRidleyLandingAttack");
constinit CClass CCharClassRidleyMegaSwipeAttack::s_class = a_class<CCharClassRidleyMegaSwipeAttack, CCharClassRidleyAttack>("CCharClassRidleyMegaSwipeAttack");
constinit CClass CCharClassRidleyStompAttack::s_class = a_class<CCharClassRidleyStompAttack, CCharClassRidleyAttack>("CCharClassRidleyStompAttack");
constinit CClass CCharClassRidleySwipeAttack::s_class = a_class<CCharClassRidleySwipeAttack, CCharClassRidleyAttack>("CCharClassRidleySwipeAttack");
constinit CClass CCharClassRidleyTakeOffAttack::s_class = a_class<CCharClassRidleyTakeOffAttack, CCharClassRidleyAttack>("CCharClassRidleyTakeOffAttack");
constinit CClass CRidleyAttack::s_class = a_class<CRidleyAttack, CAttack>("CRidleyAttack");
constinit CClass CRidleyLandingAttack::s_class = a_class<CRidleyLandingAttack, CRidleyAttack>("CRidleyLandingAttack");
constinit CClass CRidleyMegaSwipeAttack::s_class = a_class<CRidleyMegaSwipeAttack, CRidleyAttack>("CRidleyMegaSwipeAttack");
constinit CClass CRidleyStompAttack::s_class = a_class<CRidleyStompAttack, CRidleyAttack>("CRidleyStompAttack");
constinit CClass CRidleySwipeAttack::s_class = a_class<CRidleySwipeAttack, CRidleyAttack>("CRidleySwipeAttack");
constinit CClass CRidleyTakeOffAttack::s_class = a_class<CRidleyTakeOffAttack, CRidleyAttack>("CRidleyTakeOffAttack");

namespace {

using State = CEnemyMovement::State;

CRidleyAIComponent* ridley_of(const CEntity& entity) { return dynamic_cast<CRidleyAIComponent*>(entity.way(Way::kAI)); }
CEnemyMovement* movement_of(const CEntity& entity) { return dynamic_cast<CEnemyMovement*>(entity.way(Way::kEnemyMovement)); }

float x_of(const CEntity& entity) { return entity.place.place().x; }

void go_over_to(const CEntity& own, State to) {
    CEnemyMovement* const moves = movement_of(own);
    if (!moves) return;
    moves->go_over_to(to);
    if (const CRidleyAIComponent* const ai = ridley_of(own)) moves->use_collider(to == State::kFlying ? ai->m_flying : ai->m_usual);
}

void use_collider(const CEntity& own, Collider* CRidleyAIComponent::*which) {
    CEnemyMovement* const moves = movement_of(own);
    const CRidleyAIComponent* const ai = ridley_of(own);
    if (moves && ai) moves->use_collider(ai->*which);
}

void distances_from_above(CEntity& own, float* least, float* most) {
    const CEntity* const target = target_of(own);
    *least = *most = target && is_behind(own, *target) ? std::fabs(canonical(x_of(*target) - x_of(own))) : 0.0f;
}

// Not a ball on a steep floor, nor a target in a Space Jump's spin well above him.
bool swipe_can_hit(const CEntity& own, float high) {
    constexpr float kAbove = 100.0f;
    const CEntity* const target = target_of(own);
    if (!target) return true;
    return !is_ball_on_slope(own, *target, high) && !(in_space_jump(*target) && plane::whole(kAbove) < plane::whole(canonical(target->place.place().y - own.place.place().y)));
}

}  // namespace

bool in_space_jump(const CEntity& her) {
    const auto* const samus = dynamic_cast<const CSamusMovement*>(her.way(Way::kSamusMovement));
    return samus && samus->space_jumps > 0 && action_has(her, "Spin Jump");
}

bool is_behind(CEntity& own, const CEntity& target) {
    const float angle = own.place.angles().y, here = x_of(own), there = x_of(target);
    return (angle > 0 && there < here) || (angle < 0 && here < there);
}

bool is_ball_on_slope(const CEntity& own, const CEntity& target, float high) {
    constexpr float kSteep = 0.7f;
    const CRidleyAIComponent* const ai = ridley_of(own);
    const auto* const ball = ai ? dynamic_cast<const CMorphBallMovement*>(target.way(Way::kMorphBallMovement)) : nullptr;
    return ball && !ball->in_air && ball->kept_touch.m_collider && plane::whole(ball->kept_touch.m_contact.m_normal.y) < plane::whole(kSteep) &&
           plane::whole(high) < plane::whole(std::fabs(canonical(target.place.place().y - ai->m_room.least.y)));
}

CRidleyAttack::~CRidleyAttack() { listen_to(nullptr); }

void CRidleyAttack::listen_to(CAnimationComponent* animation) {
    if (auto* const last = static_cast<CAnimationComponent*>(m_listened.get())) last->stop_listening(*this);
    m_listened.clear();
    if (!animation) return;
    m_listened = ObjectRef(animation);
    animation->listen(*this);
}

void CRidleyAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_ridley = dynamic_cast<const CCharClassRidleyAttack*>(its);
}

void CRidleyAttack::begins() {
    CAnimationComponent* const animation = m_its_ridley && m_its_ridley->m_hears_actions ? animation_of(*m_entity) : nullptr;
    if (animation) listen_to(animation);
}

void CRidleyAttack::ends() {
    if (m_its_ridley && m_its_ridley->m_hears_actions) listen_to(nullptr);
}

bool CRidleyAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (ai && target && m_its_ridley) {              // FIX (A): settings of another kind, or none, which the original reads all the same
        const float edge = m_entity->place.angles().y > 0 ? ai->m_room.most.x : ai->m_room.least.x;
        const auto is_too_near = [edge](const CEntity& one, float least) { return least > 0 && std::fabs(canonical(x_of(one) - edge)) < least; };
        if (is_too_near(*m_entity, m_its_ridley->m_least_to_edge) || is_too_near(*target, m_its_ridley->m_target_least_to_edge)) return false;
    }
    return CAttack::may_be_chosen(asked, number);
}

float CRidleyAttack::to_edge() const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (!ai) return 0x1.fffffep+127f;
    const float here = x_of(*m_entity);
    return m_entity->place.angles().y > 0 ? canonical(ai->m_room.most.x - here) : canonical(here - ai->m_room.least.x);
}

void CRidleyLandingAttack::begins() {
    CRidleyAttack::begins();
    go_over_to(*m_entity, State::kWalking);
}

void CRidleyLandingAttack::event_148() {
    CEnemyMovement* const moves = movement_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (moves && target && is_behind(*m_entity, *target)) moves->turn_round(true);
}

bool CRidleyLandingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (ai && (!ai->can_come_down(0) || (ai->m_forced_attack.empty() && ai->m_wants != State::kWalking))) return false;
    return CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyLandingAttack::distances(int32_t, float* least, float* most) const { distances_from_above(*m_entity, least, most); }

void CRidleyTakeOffAttack::begins() {
    CRidleyAttack::begins();
    go_over_to(*m_entity, State::kFlying);
}

bool CRidleyTakeOffAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (ai && ai->m_forced_attack.empty() && ai->m_wants != State::kFlying) return false;
    return CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyStompAttack::begins() {
    CRidleyAttack::begins();
    use_collider(*m_entity, &CRidleyAIComponent::m_usual);
}

void CRidleyStompAttack::ends() {
    CRidleyAttack::ends();
    if (m_entity->way(Way::kAnimation) && !action_has(*m_entity, "Ridley Preset Change")) use_collider(*m_entity, &CRidleyAIComponent::m_flying);
}

bool CRidleyStompAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kStood = 0.1f, kNearEdge = 600.0f;
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if (ai && !ai->can_come_down(0)) return false;
    if (ai && target) {
        if ((action_has(*target, "Run") && plane::whole(ai->m_target_stands_for) < plane::whole(kStood)) || in_space_jump(*target)) return false;
        const auto is_far_from = [target](float edge) { return plane::whole(kNearEdge) < plane::whole(std::fabs(canonical(edge - x_of(*target)))); };
        if ((number == 1 || number == 2) && is_far_from(ai->m_room.least.x) && is_far_from(ai->m_room.most.x)) return false;
    }
    return CRidleyAttack::may_be_chosen(asked, number);
}

void CRidleyStompAttack::distances(int32_t, float* least, float* most) const { distances_from_above(*m_entity, least, most); }

bool CRidleySwipeAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return swipe_can_hit(*m_entity, 200) && CRidleyAttack::may_be_chosen(asked, number); }

bool CRidleyMegaSwipeAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return swipe_can_hit(*m_entity, 250) && CRidleyAttack::may_be_chosen(asked, number); }

}  // namespace msr::game
