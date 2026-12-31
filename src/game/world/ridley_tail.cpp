#include "game/world/ridley_tail.h"

#include <cmath>
#include <limits>
#include <numbers>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/declare.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/faction_component.h"
#include "game/world/model_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/shock_wave.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassRidleyCircularTailAttack::s_class = a_class<CCharClassRidleyCircularTailAttack, CCharClassRidleyAttack>("CCharClassRidleyCircularTailAttack");
constinit CClass CCharClassRidleyTailPricksAdvancedAttack::s_class = a_class<CCharClassRidleyTailPricksAdvancedAttack, CCharClassRidleyAttack>("CCharClassRidleyTailPricksAdvancedAttack");
constinit CClass CCharClassRidleyTailPricksAttack::s_class = a_class<CCharClassRidleyTailPricksAttack, CCharClassRidleyAttack>("CCharClassRidleyTailPricksAttack");
constinit CClass CCharClassRidleyTailSweepAttack::s_class = a_class<CCharClassRidleyTailSweepAttack, CCharClassRidleyAttack>("CCharClassRidleyTailSweepAttack");
constinit CClass CRidleyCircularTailAttack::s_class = a_class<CRidleyCircularTailAttack, CRidleyAttack>("CRidleyCircularTailAttack");
constinit CClass CRidleyTailPricksAdvancedAttack::s_class = a_class<CRidleyTailPricksAdvancedAttack, CRidleyAttack>("CRidleyTailPricksAdvancedAttack");
constinit CClass CRidleyTailPricksAttack::s_class = a_class<CRidleyTailPricksAttack, CRidleyAttack>("CRidleyTailPricksAttack");
constinit CClass CRidleyTailSweepAttack::s_class = a_class<CRidleyTailSweepAttack, CRidleyAttack>("CRidleyTailSweepAttack");

namespace {

CRidleyAIComponent* ridley_of(const CEntity& entity) { return dynamic_cast<CRidleyAIComponent*>(entity.way(Way::kAI)); }
const CMorphBallMovement* ball_of(const CEntity& her) { return dynamic_cast<const CMorphBallMovement*>(her.way(Way::kMorphBallMovement)); }

// The same for both kinds of pricks.
bool prick_can_hit(const CEntity& own) {
    constexpr float kHigh = 150.0f;
    const CRidleyAIComponent* const ai = ridley_of(own);
    const CEntity* const target = target_of(own);
    if (ai && !ai->can_come_down(0)) return false;
    return !target || (!is_ball_on_slope(own, *target, kHigh) && !in_space_jump(*target));
}

}  // namespace

// Round him.

void CRidleyCircularTailAttack::take_settings(const CCharClassAttack* its) {
    CRidleyAttack::take_settings(its);
    if (its) m_its_circle = dynamic_cast<const CCharClassRidleyCircularTailAttack*>(its);
}

void CRidleyCircularTailAttack::event_148() {
    static const StringId kRests("airrelax");
    constexpr float kLow = 200.0f, kPasses = 0.7f;
    const CEntity* const target = target_of(*m_entity);
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (target && ai && animation && plane::whole(canonical(target->place.place().y - ai->m_room.least.y)) < plane::whole(kLow)) animation->play(kRests, kPasses, kOnlyAfter);
}

bool CRidleyCircularTailAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kUpright = 0.95f;
    const CEntity* const target = target_of(*m_entity);
    const CMorphBallMovement* const ball = target ? ball_of(*target) : nullptr;
    const bool hangs_on_wall = ball && ball->moves_as == BallWay::kHolds && plane::whole(kUpright) < plane::whole(std::fabs(ball->kept_touch.m_contact.m_normal.x));
    if (!hangs_on_wall && m_its_circle) {            // FIX (A): without its settings, or without a target, the original reads through null
        if (target && !(asked.m_far < 0 && asked.m_near < 0)) {
            const float above = canonical(target->place.place().y - m_entity->place.place().y);
            if (m_its_circle->m_most_above < above || !(m_its_circle->m_least_above <= above)) return false;
        }
        const CRidleyAIComponent* const ai = ridley_of(*m_entity);
        const float least = m_its_circle->m_not_down_for;
        if (ai && ((least > 0 && ai->m_not_down_for < least) || ai->m_target_low_for != 0)) return false;
    }
    return CRidleyAttack::may_be_chosen(asked, number);
}

// Into the ground.

void CRidleyTailPricksAdvancedAttack::event_148() {
    static const StringId kTail("C10_Tail_SKN");
    constexpr float kBeyond = 10.0f;                 // the ends of his room
    CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix joint;
    if (!ai || !target || !drawn || !drawn->joint_place(kTail, joint)) return;
    const float turned = m_entity->place.angles().y;
    ShockWave wave;
    wave.m_actor = StringId("ridleytailprickshockwave");
    wave.m_at = {joint.rows[0][3], joint.rows[1][3], target->place.place().z};
    wave.m_on_floor = true;
    wave.m_side = uint32_t(Side::kPlayers);
    wave.m_hit.m_damage_name = StringId("fDamageRidleyTailPricksAdvancedShockwave");
    wave.m_hit.m_damage = CTunableCharClassAttackComponent::s_tunable.ridley_tail_pricks_advanced_shockwave;
    wave.m_tilt = turned;
    wave.m_most = 400.0f, wave.m_seconds = 0.25f, wave.m_stays = -1.0f;
    wave.m_speed = 1600.0f, wave.m_goes = turned > 0 ? 1.0f : -1.0f;
    wave.m_left = canonical(ai->m_room.least.x - kBeyond), wave.m_right = canonical(ai->m_room.most.x + kBeyond);
    CEntity* const sent = send_shock_wave(wave, *m_entity);
    if (!sent) return;                               // FIX (A): the original reads through null
    if (turned < 0) sent->face({0, std::numbers::pi_v<float>, 0});
    ai->m_prick_wave = EntityHandle(sent);
}

bool CRidleyTailPricksAdvancedAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return prick_can_hit(*m_entity) && CRidleyAttack::may_be_chosen(asked, number); }

void CRidleyTailPricksAdvancedAttack::distances(int32_t number, float* least, float* most) const {
    CRidleyAttack::distances(number, least, most);
    const CEntity* const target = target_of(*m_entity);
    const CMorphBallMovement* const ball = target ? ball_of(*target) : nullptr;
    if (!ball) return;
    const float speed = ball->real_speed.x, turned = m_entity->place.angles().y;
    if ((turned > 0 && speed >= 0) || (turned < 0 && speed <= 0)) *least = *most = 400.0f;
}

bool CRidleyTailPricksAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return prick_can_hit(*m_entity) && CRidleyAttack::may_be_chosen(asked, number); }

// Over the ground.

void CRidleyTailSweepAttack::take_settings(const CCharClassAttack* its) {
    CRidleyAttack::take_settings(its);
    if (its) m_its_sweep = dynamic_cast<const CCharClassRidleyTailSweepAttack*>(its);
}

void CRidleyTailSweepAttack::begins() {
    CRidleyAttack::begins();
    m_stops = false;
}

float CRidleyTailSweepAttack::to_wall() const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    if (!ai) return std::numeric_limits<float>::max();
    const float here = m_entity->place.place().x;
    return m_entity->place.angles().y > 0 ? canonical(ai->m_room.most.x - here) : canonical(here - ai->m_room.least.x);
}

void CRidleyTailSweepAttack::step(float /*delta*/) {
    static const StringId kTurns("attacktailsweepturn"), kAtWall("attacktailsweepwall");
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (m_stops || !animation || !m_its_sweep || action_has(*m_entity, "Ridley Ignore Tail Sweep End")) return;   // FIX (A): without its settings the original reads through null
    if (to_wall() <= m_its_sweep->m_stops_from_wall) {
        animation->play(kAtWall);
        m_stops = true;
        return;
    }
    const CEntity* const target = target_of(*m_entity);
    if (!target) return;
    const float here = m_entity->place.place().x, there = target->place.place().x;
    const float ahead = m_entity->place.angles().y > 0 ? canonical(there - here) : canonical(here - there);
    if (!(ahead < -m_its_sweep->m_goes_past)) return;
    animation->play(kTurns);
    m_stops = true;
}

bool CRidleyTailSweepAttack::action_ended(const Action& ended) {
    static const StringId kAtWall("attacktailsweepwall"), kEnds("attacktailsweepwallend"), kEndsTurning("attacktailsweepwallendturn");
    const CEntity* const target = target_of(*m_entity);
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (ended.name == kAtWall && target && animation) animation->play(is_behind(*m_entity, *target) ? kEndsTurning : kEnds);
    return true;
}

bool CRidleyTailSweepAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CRidleyAIComponent* const ai = ridley_of(*m_entity);
    const CEntity* const target = target_of(*m_entity);
    if ((ai && !ai->can_come_down(0)) || (target && in_space_jump(*target))) return false;
    return CRidleyAttack::may_be_chosen(asked, number);
}

}  // namespace msr::game
