#include "game/world/gamma_lightning.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_electric_pulse.h"
#include "game/world/model_component.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGammaElectricDischargeAirAttack::s_class = a_class<CCharClassGammaElectricDischargeAirAttack, CCharClassGammaAttack>("CCharClassGammaElectricDischargeAirAttack");
constinit CClass CCharClassGammaElectricDischargeAttack::s_class = a_class<CCharClassGammaElectricDischargeAttack, CCharClassGammaAttack>("CCharClassGammaElectricDischargeAttack");
constinit CClass CCharClassGammaElectricDischargeTargetedAttack::s_class = a_class<CCharClassGammaElectricDischargeTargetedAttack, CCharClassGammaAttack>("CCharClassGammaElectricDischargeTargetedAttack");
constinit CClass CCharClassGammaElectricMinesAttack::s_class = a_class<CCharClassGammaElectricMinesAttack, CCharClassBaseAlphaElectricMinesAttack>("CCharClassGammaElectricMinesAttack");
constinit CClass CCharClassGammaElectricPulseAttack::s_class = a_class<CCharClassGammaElectricPulseAttack, CCharClassAttack>("CCharClassGammaElectricPulseAttack");
constinit CClass CGammaElectricDischargeAirAttack::s_class = a_class<CGammaElectricDischargeAirAttack, CGammaAttack>("CGammaElectricDischargeAirAttack");
constinit CClass CGammaElectricDischargeAttack::s_class = a_class<CGammaElectricDischargeAttack, CGammaAttack>("CGammaElectricDischargeAttack");
constinit CClass CGammaElectricDischargeTargetedAttack::s_class = a_class<CGammaElectricDischargeTargetedAttack, CGammaAttack>("CGammaElectricDischargeTargetedAttack");
constinit CClass CGammaElectricMinesAttack::s_class = a_class<CGammaElectricMinesAttack, CBaseAlphaElectricMinesAttack>("CGammaElectricMinesAttack");
constinit CClass CGammaGiantElectricMineAttack::s_class = a_class<CGammaGiantElectricMineAttack, CBaseAlphaGiantElectricMineAttack>("CGammaGiantElectricMineAttack");
constinit CClass CCharClassGammaGiantElectricMineAttack::s_class =
    a_class<CCharClassGammaGiantElectricMineAttack, CCharClassBaseAlphaGiantElectricMineAttack>("CCharClassGammaGiantElectricMineAttack");
constinit CClass CGammaElectricPulseAttack::s_class = a_class<CGammaElectricPulseAttack, CAttack>("CGammaElectricPulseAttack");

namespace {

using Flying = CCharClassAttack::Flying;

CGammaAIComponent* gamma_of(const CEntity* entity) { return entity ? dynamic_cast<CGammaAIComponent*>(entity->way(Way::kAI)) : nullptr; }
const CSamusMovement* samus_of(const CEntity& her) { return dynamic_cast<const CSamusMovement*>(her.way(Way::kSamusMovement)); }
// In a spin that has a Space Jump in it. @ 0x005A9F00
bool space_jumps(const CEntity& her) { return samus_of(her) && samus_of(her)->space_jumps > 0 && action_has(her, "Spin Jump"); }
bool grapples(const CEntity& her) { return action_has(her, "Grapple"); }                             // @ 0x005A9C58

float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 past(const Vector3& from, const Vector3& way, float far) {
    return {canonical(from.x + canonical(way.x * far)), canonical(from.y + canonical(way.y * far)), canonical(from.z + canonical(way.z * far))};
}
float square_between(const CEntity& a, const CEntity& b) {
    const Vector3 off = less(a.place.place(), b.place.place());
    return dot(off, off);
}

// So long after it came on it plays its end.
void go_on(const CEntity& own, bool is_on, float& on_for, float lasts, const StringId& end, float delta) {
    if (!is_on) return;
    on_for = canonical(on_for + delta);
    if (lasts < on_for && own.way(Way::kAnimation)) start_action(own, end.c_str());
}

// Where CLIMB takes her: before it, as high over it as a wall, where she hangs or holds on to it.
bool could_climb_at(const CGammaAIComponent& ai, const CEntity& her) {
    constexpr float kLeastUp = 320.0f, kMostUp = 450.0f, kMostUpBall = 430.0f, kUpright = 0.1f;
    using Climb = CGammaAIComponent::Climb;
    if (ai.m_climb != Climb::kAtWall && ai.m_climb != Climb::kNotYetAtWall && ai.m_climb != Climb::kCannot) return false;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her.way(Way::kMorphBallMovement));
    const Vector3 there = her.place.place(), here = ai.entity->place.place();
    const float angle = ai.entity->place.angles().y;
    if ((angle > 0 && here.x < there.x) || (angle < 0 && there.x < here.x)) {   // with her behind it her height doesn't count, as in the original
        const float up = canonical(there.y - here.y);
        if (!(kLeastUp < up && up < (ball ? kMostUpBall : kMostUp))) return false;
    }
    if (her.way(Way::kSamusMovement) && !action_has(her, "Hang")) return false;
    if (!ball || ball->in_air || ball->moves_as != BallWay::kHolds) return true;
    return ball->kept_touch.m_collider && std::fabs(canonical(ball->kept_touch.m_contact.m_normal.y)) < kUpright;
}

}  // namespace

// FIX (A): without a turned box of that kind it may not, where the original reads through null.
bool CGammaElectricDischargeAirAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kStill = 0.001f, kAround = 40.0f, kAside = 50.0f, kFrom = 120.0f, kHalfTurn = std::numbers::pi_v<float>;
    static const StringId kKind("electricdischarge");
    if (!CGammaAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const her = target_of(*m_entity);
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    auto* const colliders = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    if (!her || !ai || !colliders) return false;
    if (const auto* const moves = dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement))) {
        const float speed = moves->real_speed_length;
        if (0 < canonical(speed - kStill) || canonical(speed + kStill) < 0) return false;
    }
    const Collider* const its = colliders->find_kind(kKind);
    const auto* const box = its ? dynamic_cast<const TurnedBoxShape*>(its->m_shape.get()) : nullptr;
    if (!box) return false;
    const float radius = canonical(box->m_size.x + kAround), half = canonical(kAround + canonical(box->m_size.y * 0.5f));

    const bool to_right = m_entity->place.angles().y > 0;
    const float down = canonical(canonical(ai->settings().m_discharge_cone * (to_right ? -kHalfTurn : kHalfTurn)) * 0.0055555557f);
    const Vector2 bent = turned(Vector2{to_right ? 1.0f : -1.0f, 0}, down);
    const Vector3 way{bent.x, bent.y, 0}, across{bent.y, canonical(-bent.x), 0};
    const Vector3 here = m_entity->place.place(), there = her->place.place();
    const Vector3 from = past({canonical((to_right ? kAside : -kAside) + here.x), here.y, here.z}, way, kFrom);
    const Vector3 off = less(there, from);
    if (!(dot(off, off) <= canonical(radius * radius))) return false;
    const float one = dot(less(there, past(from, across, half)), {-across.x, -across.y, -across.z});
    const float other = dot(less(there, past(from, across, -half)), across);
    return one >= 0 && other >= 0;
}

void CGammaElectricDischargeAttack::take_settings(const CCharClassAttack* its) {
    CGammaAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaElectricDischargeAttack*>(its);
}

void CGammaElectricDischargeAttack::begins() {
    m_is_on = false;
    m_on_for = 0;
}

void CGammaElectricDischargeAttack::step(float delta) {
    if (m_its_own && m_entity) go_on(*m_entity, m_is_on, m_on_for, m_its_own->m_lasts, m_its_own->m_end, delta);
}

bool CGammaElectricDischargeAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CGammaAttack::may_be_chosen(asked, number)) return false;
    const auto* const moves = asked.m_own ? dynamic_cast<const CEnemyMovement*>(asked.m_own->way(Way::kEnemyMovement)) : nullptr;
    return !moves || !m_its_own || !(moves->seconds_not_flying < m_its_own->m_not_before);
}

void CGammaElectricDischargeTargetedAttack::take_settings(const CCharClassAttack* its) {
    CGammaAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaElectricDischargeTargetedAttack*>(its);
}

void CGammaElectricDischargeTargetedAttack::begins() {
    m_is_on = m_looks = false;
    m_on_for = 0;
}

void CGammaElectricDischargeTargetedAttack::step(float delta) {
    if (m_its_own && m_entity && !m_its_own->m_end.empty()) go_on(*m_entity, m_is_on, m_on_for, m_its_own->m_lasts, m_its_own->m_end, delta);
}

// FIX (A), here and where it is used: without a neck the original reads through null.
CLookAtPosControl* CGammaElectricDischargeTargetedAttack::neck() const {
    static const StringId kNeck("neck");
    const CAnimationComponent* const animation = animation_of(*m_entity);
    return animation && animation->m_tree ? dynamic_cast<CLookAtPosControl*>(animation->m_tree->control(kNeck)) : nullptr;
}

void CGammaElectricDischargeTargetedAttack::ends() {
    if (!m_looks) return;
    m_looks = false;
    if (CLookAtPosControl* const its = neck()) its->turn_off();
}

void CGammaElectricDischargeTargetedAttack::look_at_her(const CEntity& her) const {
    constexpr float kLower = 50.0f, kHigher = 150.0f;
    constexpr uint16_t kLooksAlong = 1, kUp = 5;
    CLookAtPosControl* const its = neck();
    if (!its) return;
    Vector3 at = her.place.place();
    if (const CSamusMovement* const samus = samus_of(her); samus && !grapples(her)) {
        if (!space_jumps(her)) at.y = canonical(at.y + kHigher);
        else if (samus->real_speed.y > 0) at.y = canonical(at.y - kLower);
    }
    its->m58 = kLooksAlong, its->m5A = kUp;
    its->look_at(at, -1.0f);
    its->m28 = 0.15f, its->m2C = 0.66f;
    its->m5C[3] = 0, its->m5C[4] = -1.5f, its->m5C[5] = 0.3f;
    its->turn_on();
}

void CGammaElectricDischargeTargetedAttack::event_148() {
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    if (!her || !m_entity->way(Way::kModelUpdater)) return;
    if (!m_looks) m_looks = true, look_at_her(*her);
    else if (!m_is_on) m_is_on = true;
    else ends();
}

bool CGammaElectricDischargeTargetedAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kFar = 1200.0f;
    if (!CGammaAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const her = target_of(*m_entity);
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    if (!her || !ai || !m_its_own) return false;     // FIX (A): the original reads through null
    const CSamusMovement* const samus = samus_of(*her);
    if (!ai->m_target_over_floor || !samus) return false;
    const float square = square_between(*her, *m_entity);
    if (samus->space_jump_seconds < ai->settings().m_spins_for) {
        const float least = m_its_own->m_least_hanging;
        if (least <= 0 || !grapples(*her) || square <= canonical(least * least)) return false;
    }
    return square <= kFar * kFar;
}

bool CGammaElectricMinesAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    if (ai) {
        const CAINavigationComponent* const navigation = navigation_of(*m_entity);
        const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
        if (follows && follows->m_at < 0) return false;
        if (ai->m_forced_attack.empty() && ai->settings().m_is_evolved) return false;
        if (ai->is_about_to_change() || !ai->m_target_over_floor) return false;
    }
    return CBaseAlphaElectricMinesAttack::may_be_chosen(asked, number);
}

bool CGammaGiantElectricMineAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (const CGammaAIComponent* const ai = gamma_of(m_entity)) {
        if (ai->m_is_frozen || ai->is_about_to_change()) return false;
        if (ai->m_forced_attack.empty() && !ai->settings().m_is_evolved) return false;
        const CEntity* const her = target_of(*m_entity);
        if (her && samus_of(*her) && space_jumps(*her)) return false;
        const bool same_floor = ai->m_her_floor >= 0 && ai->m_her_floor == ai->m_own_floor;
        if (!same_floor && !target_is_at_electric_ground(*m_entity)) return false;
    }
    return CBaseAlphaGiantElectricMineAttack::may_be_chosen(asked, number);
}

void CGammaElectricPulseAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaElectricPulseAttack*>(its);
}

void CGammaElectricPulseAttack::event_148() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    constexpr float kBefore = 150.0f;                // nearer to who looks at the screen
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    if (!ai || !m_its_own) return;
    const StringId& actor = ai->settings().m_pulse;
    CEntity* const made = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
    if (!made) return;
    const Vector3 here = m_entity->place.place();
    made->put_at({here.x, here.y, canonical(here.z + kBefore)});
    if (auto* const pulse = dynamic_cast<CGammaElectricPulse*>(made->part(StringId("ELECTRICPULSE")))) {
        pulse->m_whose = EntityHandle(m_entity);
        pulse->m_waits = m_its_own->m_waits;
        pulse->m_reach = m_its_own->m_reach;
        pulse->m_goes_out_for = m_its_own->m_goes_out_for;
        pulse->m_damage = ai->settings().m_pulse_damage;
    }
    if (CScriptComponent* const script = script_of(*m_entity)) script->call_own("OnBombFire");
}

bool CGammaElectricPulseAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kAside = 0.8f;
    const CGammaAIComponent* const ai = gamma_of(m_entity);
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    if (!ai || !m_its_own) return false;             // FIX (A): the original reads through null
    const bool on_ground = m_its->m_flying == Flying::kNot;
    const bool minds_look = asked.m_minds_look && asked.m_own && her && ai->m_target_over_floor;
    if (minds_look && (on_ground || m_its_own->m_looks_to_target) && !looks_to(*asked.m_own, *her)) return false;
    if (ai->is_about_to_change() || ai->m_is_frozen || ai->m_pulse_out) return false;
    if (!her) return !on_ground && CAttack::may_be_chosen(asked, number);
    const CSamusMovement* const samus = samus_of(*her);
    const bool is_early = ai->m_since_attack <= ai->settings().m_pulse_early || (samus && ai->settings().m_spins_for <= samus->space_jump_seconds);
    if (on_ground && ai->m_target_over_floor && is_early) {
        if (!ai->m_target_there) return false;
        if (!(samus && grapples(*her)) && ai->m_on_screen_for < m_its->m_on_screen_for) return false;
    }

    const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(her->way(Way::kModelUpdater));
    const auto* const moves = dynamic_cast<const CMovementComponent*>(her->way(Way::kMovement));
    const Vector3 there = her->place.place(), here = m_entity->place.place();
    float reach = std::max(m_its_own->m_reach, 0.0f);
    if (model && moves && !moves->in_air && here.y < there.y) reach = canonical(reach + model->m_floor);
    if (canonical(reach * reach) < square_between(*her, *m_entity)) return false;
    if (m_its->m_flying == Flying::kOnly && canonical(reach * kAside) < std::fabs(canonical(there.x - here.x))) return false;
    if (samus ? samus->in_air && !space_jumps(*her) && !grapples(*her) : moves && moves->in_air) return false;
    if (on_ground && could_climb_at(*ai, *her)) return false;
    return CAttack::may_be_chosen(asked, number);
}

}  // namespace msr::game
