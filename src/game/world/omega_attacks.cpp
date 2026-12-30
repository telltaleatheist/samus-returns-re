#include "game/world/omega_attacks.h"

#include <cmath>
#include <optional>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_attacks.h"
#include "game/world/life_component.h"
#include "game/world/omega_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassOmegaBiteAttack::s_class = a_class<CCharClassOmegaBiteAttack, CCharClassAttack>("CCharClassOmegaBiteAttack");
constinit CClass CCharClassOmegaClawAttack::s_class = a_class<CCharClassOmegaClawAttack, CCharClassAttack>("CCharClassOmegaClawAttack");
constinit CClass CCharClassOmegaCrushingJumpAttack::s_class = a_class<CCharClassOmegaCrushingJumpAttack, CCharClassAttack>("CCharClassOmegaCrushingJumpAttack");
constinit CClass CCharClassOmegaTailAttack::s_class = a_class<CCharClassOmegaTailAttack, CCharClassAttack>("CCharClassOmegaTailAttack");
constinit CClass COmegaBiteAttack::s_class = a_class<COmegaBiteAttack, CAttack>("COmegaBiteAttack");
constinit CClass COmegaClawAttack::s_class = a_class<COmegaClawAttack, CAttack>("COmegaClawAttack");
constinit CClass COmegaCrushingJumpAttack::s_class = a_class<COmegaCrushingJumpAttack, CAttack>("COmegaCrushingJumpAttack");
constinit CClass COmegaTailAttack::s_class = a_class<COmegaTailAttack, CAttack>("COmegaTailAttack");

namespace {

COmegaAIComponent* omega_of(const CEntity& own) { return dynamic_cast<COmegaAIComponent*>(own.way(Way::kAI)); }

float to_side(const CEntity& own, const CEntity& her) { return std::fabs(canonical(her.place.place().x - own.place.place().x)); }

// Its target is there. True without an AI.
bool has_target(const CEntity& own) {
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    return !ai || ai->m_target_there;
}

}  // namespace

StringId CCharClassOmegaBiteAttack::action(const CEntity& own) const {
    const COmegaAIComponent* const ai = omega_of(own);
    return ai ? one_that_warns(ai->m_last_bite, m_action, m_longer, m_shorter) : m_action;
}

StringId CCharClassOmegaCrushingJumpAttack::action(const CEntity& own) const {
    const CEntity* const her = target_of(own);
    if (!her) return m_action;
    const float far = to_side(own, *her);
    return far <= m_shortest_within ? m_shortest : far <= m_shorter_within ? m_shorter : m_action;
}

bool COmegaBiteAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const COmegaAIComponent* const ai = omega_of(*m_entity);
    if (ai && ((ai->m_forced_attack.empty() && ai->m_has_shell) || !ai->m_target_there)) return false;
    return CAttack::may_be_chosen(asked, number);
}

COmegaStrikes::~COmegaStrikes() { listen_to(nullptr); }

void COmegaStrikes::listen_to(CAnimationComponent* animation) {
    if (auto* const last = static_cast<CAnimationComponent*>(m_listened.get())) last->stop_listening(*this);
    m_listened.clear();
    if (!animation) return;
    m_listened = ObjectRef(animation);
    animation->listen(*this);
}

void COmegaStrikes::begins() {
    if (CAnimationComponent* const animation = animation_of(*m_entity)) listen_to(animation);
}

void COmegaStrikes::ends() { listen_to(nullptr); }

bool COmegaClawAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return CAttack::may_be_chosen(asked, number) && has_target(*m_entity); }

bool COmegaClawAttack::action_ended(const Action& ended) {
    static const StringId kFirst("attackclaw1"), kSecond("attackclaw2"), kSecondFast("attackclaw2fast");
    constexpr float kFar = 800.0f, kNearForThird = 200.0f, kRoom = 50.0f;
    const CEntity* const her = target_of(*m_entity);
    const CLifeComponent* const life = her ? life_of(*her) : nullptr;
    CAnimationComponent* const animation = animation_of(*m_entity);
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const bool is_first = ended.name == kFirst;
    if (!life || !animation || !ai || (!is_first && !(ended.name == kSecond) && !(ended.name == kSecondFast))) return true;
    const float at = m_entity->place.place().x, far = to_side(*m_entity, *her);
    bool goes_on = is_ahead(*m_entity, at, her->place.place().x) && !(far >= kFar) && (is_first || !(far <= kNearForThird));
    if (goes_on) {
        const std::optional<float> end = ai->path_end(!(m_entity->place.angles().y > 0));
        goes_on = !end || !(std::fabs(canonical(*end - at)) <= kRoom);
    }
    const char* const next = !goes_on ? (is_first ? "attackclaw1end" : "attackclaw2end")
                             : life->cannot_be_hurt() ? (is_first ? "attackclaw2" : "attackclaw3")
                                                      : (is_first ? "attackclaw2fast" : "attackclaw3fast");
    animation->play(StringId(next));
    return is_first;
}

bool COmegaCrushingJumpAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kFloor = 0.1f;
    if (!has_target(*m_entity) || !CAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const her = target_of(*m_entity);
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    return !(ball && ball->moves_as == BallWay::kHolds && ball->kept_touch.m_collider && plane::whole(ball->kept_touch.m_contact.m_normal.y) <= plane::whole(kFloor));
}

bool COmegaTailAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return has_target(*m_entity) && CAttack::may_be_chosen(asked, number); }

void COmegaTailAttack::ends() {
    if (COmegaAIComponent* const ai = omega_of(*m_entity)) ai->m_used_tail = true;
    COmegaStrikes::ends();
}

bool COmegaTailAttack::action_ended(const Action& ended) {
    static const StringId kFirst("attacktail1");
    constexpr float kFar = 1000.0f;
    const CEntity* const her = target_of(*m_entity);
    CAnimationComponent* const animation = animation_of(*m_entity);
    const COmegaAIComponent* const ai = omega_of(*m_entity);
    if (!her || !life_of(*her) || !animation || !ai || !(ended.name == kFirst)) return true;
    if (ai->m_used_tail) crt::random();              // for a chance of which nothing came
    const bool again = ai->m_used_tail && plane::whole(to_side(*m_entity, *her)) <= plane::whole(kFar) && is_ahead(*m_entity, m_entity->place.place().x, her->place.place().x);
    animation->play(StringId(again ? "attacktail2" : "attacktail1end"));
    return false;
}

}  // namespace msr::game
