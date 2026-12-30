#include "game/world/omega_plasma.h"

#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/boss_ai.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassOmegaPlasmaArcAttack::s_class = a_class<CCharClassOmegaPlasmaArcAttack, CCharClassInitSelectorAttack>("CCharClassOmegaPlasmaArcAttack");
constinit CClass CCharClassOmegaPlasmaStreamAttack::s_class = a_class<CCharClassOmegaPlasmaStreamAttack, CCharClassInitSelectorAttack>("CCharClassOmegaPlasmaStreamAttack");
constinit CClass COmegaPlasmaArcAttack::s_class = a_class<COmegaPlasmaArcAttack, CInitSelectorAttack>("COmegaPlasmaArcAttack");
constinit CClass COmegaPlasmaFrontAttack::s_class = a_class<COmegaPlasmaFrontAttack, CInitSelectorAttack>("COmegaPlasmaFrontAttack");
constinit CClass COmegaPlasmaStreamAttack::s_class = a_class<COmegaPlasmaStreamAttack, CInitSelectorAttack>("COmegaPlasmaStreamAttack");

namespace {

// So long behind it before it turns.
constexpr float kPatience = 1.0f;

// Its target is there. True without an AI.
bool has_target(const CEntity& own) {
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    return !ai || ai->m_target_there;
}

bool is_behind(CEntity& own, const CEntity& her) {
    const float angle = own.place.angles().y, at = own.place.place().x, hers = her.place.place().x;
    return (angle > 0 && at > hers) || (angle < 0 && at < hers);
}

bool she_left_arena(const CEntity& own) {
    const auto* const ai = dynamic_cast<const CBossAIComponent*>(own.way(Way::kAI));
    return ai && !ai->m_target_inside;
}

float to_side(const CEntity& own, const CEntity& her) { return std::fabs(canonical(her.place.place().x - own.place.place().x)); }

}  // namespace

void COmegaPlasmaArcAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    if (its) m_its_arc = dynamic_cast<const CCharClassOmegaPlasmaArcAttack*>(its);
}

bool COmegaPlasmaArcAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return has_target(*m_entity) && CInitSelectorAttack::may_be_chosen(asked, number); }

void COmegaPlasmaArcAttack::begins() {
    m_from = From::kNone;
    m_behind_for = 0;
    m_from_below = m_from_above = 0;
}

void COmegaPlasmaArcAttack::event_148() {
    constexpr float kNear = 550.0f, kShare = 0x1.0002p-15f, kHalf = 0.5f;
    constexpr int32_t kInARow = 2;
    if (!m_entity || !m_entity->way(Way::kAnimation)) return;
    if (const CEntity* const her = target_of(*m_entity); her && her->way(Way::kMovement) && m_its_arc) {   // FIX (A): the original reads its settings through null
        if (plane::whole(to_side(*m_entity, *her)) < plane::whole(kNear)) {
            if (!m_its_arc->m_down.empty()) start_action(*m_entity, m_its_arc->m_down.c_str()), m_from = From::kBelow;
        } else {
            const bool from_below = m_from_above >= kInARow || (m_from_below < kInARow && canonical(float(crt::random() & 0x7FFF) * kShare) >= kHalf);
            m_from = from_below ? From::kBelow : From::kAbove;
            start_action(*m_entity, (from_below ? m_its_arc->m_up : m_its_arc->m_down).c_str());
        }
    }
    if (m_from == From::kAbove) m_from_below = 0, ++m_from_above;
    if (m_from == From::kBelow) ++m_from_below, m_from_above = 0;
}

void COmegaPlasmaArcAttack::step(float delta) {
    constexpr float kPatienceFromBelow = 0.2f;
    constexpr uint32_t kFlags = 2;
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    if (!her || !m_entity->way(Way::kAnimation)) return;
    if (is_behind(*m_entity, *her)) {
        m_behind_for = canonical(m_behind_for + delta);
        if (m_from == From::kNone || plane::whole(m_behind_for) <= plane::whole(m_from == From::kAbove ? kPatience : kPatienceFromBelow)) return;
        start_action(*m_entity, "attackplasmaarcturntail", kFlags);
    } else if (she_left_arena(*m_entity)) {
        start_action(*m_entity, "relax", kFlags);
    }
}

// How long she has been behind it is kept with its AI's values, there for anyone.
namespace {
const StringId& front() { static const StringId its("PLASMAFRONT"); return its; }
const StringId& for_seconds() { static const StringId its("Time"); return its; }
}  // namespace

bool COmegaPlasmaFrontAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const { return has_target(*m_entity) && CInitSelectorAttack::may_be_chosen(asked, number); }

void COmegaPlasmaFrontAttack::begins() {
    if (auto* const ai = m_entity ? dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI)) : nullptr) ai->m_values.set(front().hash(), for_seconds(), 0.0f);
}

void COmegaPlasmaFrontAttack::step(float delta) {
    static const StringId kEnabled("Enabled"), kMouth("DC_Shot"), kBurst("actors/characters/omega/fx/plasmablastend.bcptl");   // @ 0x0073620C
    constexpr float kAhead = 35.0f;
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    auto* const ai = m_entity ? dynamic_cast<CAIComponent*>(m_entity->way(Way::kAI)) : nullptr;
    if (!her || !ai || !m_entity->way(Way::kAnimation)) return;
    if (!is_behind(*m_entity, *her)) {
        if (she_left_arena(*m_entity)) start_action(*m_entity, "relax", kOnlyAfter);
        return;
    }
    float behind_for = 0;
    ai->m_values.get(front().hash(), for_seconds(), &behind_for);
    behind_for = canonical(behind_for + delta);
    ai->m_values.set(front().hash(), for_seconds(), behind_for);
    if (plane::whole(behind_for) <= plane::whole(kPatience)) return;
    const ActionCall::Span* const says = action_tag(*m_entity, "FX Control");
    String effect;
    const bool bursts = says && says->arguments && says->arguments->get(kEnabled.hash(), &effect);
    start_action(*m_entity, "turntail", kOnlyAfter);
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    if (!bursts || !model) return;
    Matrix mouth = scale_matrix(1, 1, 1);
    if (DrawnModel* const drawn = model->drawn_model()) drawn->joint_place(kMouth, mouth);
    Matrix from_it = turn_by({0, 0, std::numbers::pi_v<float> / 2});
    from_it.rows[0][3] = kAhead;
    const Matrix there = product(mouth, from_it);
    shared_effects().fire(kBurst, {there.rows[0][3], there.rows[1][3], there.rows[2][3]}, angles_of(there), m_entity->drift_factor, {1.0f, 1.0f, 1.0f});
}

void COmegaPlasmaStreamAttack::take_settings(const CCharClassAttack* its) {
    CInitSelectorAttack::take_settings(its);
    if (its) m_its_stream = dynamic_cast<const CCharClassOmegaPlasmaStreamAttack*>(its);
}

bool COmegaPlasmaStreamAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CInitSelectorAttack::may_be_chosen(asked, number)) return false;
    if (!m_its_stream || !(m_its_stream->m_far >= 0) || !asked.m_own) return true;
    const CEntity* const her = target_of(*asked.m_own);
    const auto* const moves = her ? dynamic_cast<const CMovementComponent*>(her->way(Way::kPlayerMovement)) : nullptr;
    return !moves || !(m_its_stream->m_far < to_side(*asked.m_own, *her)) || moves->in_air;
}

void COmegaPlasmaStreamAttack::begins() { m_looks = false; }

// FIX (A), here and where it is used: without a neck the original writes through null.
CLookAtPosControl* COmegaPlasmaStreamAttack::neck() const {
    static const StringId kNeck("neck");
    const CAnimationComponent* const animation = animation_of(*m_entity);
    return animation && animation->m_tree ? dynamic_cast<CLookAtPosControl*>(animation->m_tree->control(kNeck)) : nullptr;
}

void COmegaPlasmaStreamAttack::ends() {
    if (!m_looks) return;
    m_looks = false;
    if (CLookAtPosControl* const its = neck()) its->turn_off();
}

void COmegaPlasmaStreamAttack::step(float) {
    if (she_left_arena(*m_entity) && m_entity->way(Way::kAnimation) && m_its_stream) start_action(*m_entity, m_its_stream->m_end.c_str(), kOnlyAfter);
}

namespace {

void look_at(CLookAtPosControl* neck, const Vector3& at, float comes_in) {
    if (!neck) return;
    neck->look_at(at, -1.0f);
    neck->m28 = comes_in, neck->m2C = 0.66f;
    neck->m5C[3] = 0, neck->m5C[4] = -1.2f, neck->m5C[5] = 0.9f;
    neck->turn_on();
}

}  // namespace

void COmegaPlasmaStreamAttack::event_148() {
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    if (!her || !m_entity->way(Way::kModelUpdater)) return;
    if (m_looks) return ends();
    m_looks = true;
    constexpr uint16_t kLooksAlong = 1, kUp = 5;
    CLookAtPosControl* const its = neck();
    if (its) its->m58 = kLooksAlong, its->m5A = kUp;
    look_at(its, her->place.place(), 0.15f);
}

void COmegaPlasmaStreamAttack::event_142() {
    constexpr float kFloor = 0.1f, kFarther = 150.0f;
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    if (!ball || !m_entity->way(Way::kModelUpdater) || ball->moves_as != BallWay::kHolds) return;
    if (!ball->kept_touch.m_collider || plane::whole(ball->kept_touch.m_contact.m_normal.y) > plane::whole(kFloor)) return;
    Vector3 at = her->place.place();
    const float rolls = ball->real_speed.x, angle = m_entity->place.angles().y;
    if (angle > 0 && rolls > 0) at.x = canonical(at.x + kFarther);
    else if (angle < 0 && rolls < 0) at.x = canonical(at.x - kFarther);
    look_at(neck(), at, 0.08f);
}

}  // namespace msr::game
