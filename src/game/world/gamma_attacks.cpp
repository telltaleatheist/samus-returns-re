#include "game/world/gamma_attacks.h"

#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/object_place.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/gamma_ai.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassGammaAttack::s_class = a_class<CCharClassGammaAttack, CCharClassAttack>("CCharClassGammaAttack");
constinit CClass CCharClassGammaClimbAttack::s_class = a_class<CCharClassGammaClimbAttack, CCharClassGammaAttack>("CCharClassGammaClimbAttack");
constinit CClass CCharClassGammaLandingAttack::s_class = a_class<CCharClassGammaLandingAttack, CCharClassGammaAttack>("CCharClassGammaLandingAttack");
constinit CClass CCharClassGammaTakeOffAttack::s_class = a_class<CCharClassGammaTakeOffAttack, CCharClassGammaAttack>("CCharClassGammaTakeOffAttack");
constinit CClass CCharClassGammaStingAttack::s_class = a_class<CCharClassGammaStingAttack, CCharClassGammaAttack>("CCharClassGammaStingAttack");
constinit CClass CCharClassGammaUnblockeableStingAttack::s_class = a_class<CCharClassGammaUnblockeableStingAttack, CCharClassGammaAttack>("CCharClassGammaUnblockeableStingAttack");
constinit CClass CCharClassGammaElectrifyAttack::s_class = a_class<CCharClassGammaElectrifyAttack, CCharClassElectrifyFloorAttack>("CCharClassGammaElectrifyAttack");
constinit CClass CGammaAttack::s_class = a_class<CGammaAttack, CAttack>("CGammaAttack");
constinit CClass CGammaClimbAttack::s_class = a_class<CGammaClimbAttack, CGammaAttack>("CGammaClimbAttack");
constinit CClass CGammaLandingAttack::s_class = a_class<CGammaLandingAttack, CGammaAttack>("CGammaLandingAttack");
constinit CClass CGammaTakeOffAttack::s_class = a_class<CGammaTakeOffAttack, CGammaAttack>("CGammaTakeOffAttack");
constinit CClass CGammaAerialRammingAttack::s_class = a_class<CGammaAerialRammingAttack, CAerialRammingAttack>("CGammaAerialRammingAttack");
constinit CClass CGammaStingAttack::s_class = a_class<CGammaStingAttack, CGammaAttack>("CGammaStingAttack");
constinit CClass CGammaUnblockeableStingAttack::s_class = a_class<CGammaUnblockeableStingAttack, CGammaAttack>("CGammaUnblockeableStingAttack");
constinit CClass CGammaElectrifyAttack::s_class = a_class<CGammaElectrifyAttack, CElectrifyFloorAttack>("CGammaElectrifyAttack");

namespace {

constexpr uint32_t kWallsAndMore = 3;
constexpr float kFarDown = 4000.0f;

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }

float between(const Vector3& a, const Vector3& b) {
    const float x = canonical(a.x - b.x), y = canonical(a.y - b.y), z = canonical(a.z - b.z);
    return canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
}

CGammaAIComponent* gamma_of(const CEntity& entity) { return dynamic_cast<CGammaAIComponent*>(entity.way(Way::kAI)); }

// It wants to land or to take off and nothing else is asked of it, or its ice begins to break.
bool is_about_to_change(const CGammaAIComponent& ai) { return ai.m_begins_to_thaw || (ai.m_forced_attack.empty() && (ai.m_wants_to_land || ai.m_wants_to_take_off)); }

Collider* collider_of(const CEntity& entity) {
    auto* const moves = dynamic_cast<CCharacterMovement*>(entity.way(Way::kMovement));
    Collider* const its = moves && g_level_shapes ? moves->collider() : nullptr;
    return its && its->m_shape ? its : nullptr;
}

// What that collider meets first on its way straight down from there.
bool meets_below(const Collider& its, const Vector3& from, NearestTouch& first) {
    const Vector2 down{canonical(canonical(from.x - 0.0f) - from.x), canonical(canonical(from.y - kFarDown) - from.y)};
    return g_level_shapes->m_space.test_way(kWallsAndMore, *its.m_shape, place_and_scale(from, {1, 1, 1}), down, &first);
}

// The edge that was touched reaches farther to both sides of that place than half of the collider's width.
bool has_room_beside(const Touch& touch, const Collider& its) {
    const auto* const shape = touch.m_collider ? dynamic_cast<const PolygonsShape*>(touch.m_collider.get()->m_shape.get()) : nullptr;
    const uint32_t number = touch.m_edge >> 16 & 0x7FFF, edge = touch.m_edge & 0xFFFF;
    if (!shape || number >= shape->m_polygons.size() || edge >= plane::edges_of(shape->m_polygons.begin()[number])) return false;
    const plane::Edge floor = plane::edge_of(shape->m_polygons.begin()[number], edge);
    const Vector2 along = plane::minus(floor.to, floor.from), to_it = plane::minus(floor.from, plane::xy(touch.m_contact.m_at));
    const float length = canonical(std::sqrt(canonical(plane::dot(along, along))));
    const float share = canonical(canonical(std::sqrt(canonical(plane::dot(to_it, to_it)))) / length);
    const Bounds3 box = its.m_shape->box(its.m_shape->m_place);
    const float half = canonical(canonical(box.most.x - box.least.x) * 0.5f);
    return half < canonical(length * share) && half < canonical(canonical(1.0f - share) * length);
}

}  // namespace

void CCharClassGammaAttack::declare(Declare<CCharClassGammaAttack>& d) { d.property<&CCharClassGammaAttack::m_frozen>("m_bFrozen", true); }

void CGammaAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_gamma = dynamic_cast<const CCharClassGammaAttack*>(its);
}

bool CGammaAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const bool may = CAttack::may_be_chosen(asked, number);
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    if (!may || !ai || !m_its_gamma) return may;     // FIX (A): settings of another kind, which the original reads all the same
    if (m_its_gamma->m_minds_ice && ai->m_is_frozen != m_its_gamma->m_frozen) return false;
    if (m_its_gamma->m_target_on_floor && !ai->m_target_over_floor) return false;
    const bool is_free = ai->m_forced_attack.empty();
    if (m_its_gamma->m_not_before_landing && is_free && ai->m_wants_to_land) return false;
    return !ai->m_begins_to_thaw && !(m_its_gamma->m_not_before_takeoff && is_free && ai->m_wants_to_take_off);
}

bool CGammaClimbAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kAside = 300.0f, kLeastUp = 320.0f, kMostUp = 450.0f, kMostUpBall = 430.0f, kUpright = 0.1f;
    using Climb = CGammaAIComponent::Climb;
    const CEntity* const her = m_entity ? target_of(*m_entity) : nullptr;
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    if (!her || !ai) return CGammaAttack::may_be_chosen(asked, number);
    if (ai->m_is_frozen || (ai->m_climb != Climb::kAtWall && ai->m_climb != Climb::kCannot)) return false;
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement));
    const Vector3 there = her->place.place(), here = m_entity->place.place();
    const float angle = m_entity->place.angles().y;
    // With her behind it neither counts, as in the original.
    if ((angle > 0 && there.x > here.x) || (angle < 0 && there.x < here.x)) {
        const float up = canonical(there.y - here.y);
        if (kAside <= std::fabs(canonical(there.x - here.x)) || up <= kLeastUp || (ball ? kMostUpBall : kMostUp) <= up) return false;
    }
    if (her->way(Way::kSamusMovement) && !action_has(*her, "Hang")) return false;
    if (ball && !ball->in_air && ball->moves_as == BallWay::kHolds) {
        const float upright = canonical(ball->kept_touch.m_contact.m_normal.y);
        if (!ball->kept_touch.m_collider || upright >= kUpright || upright < -kUpright) return false;
    }
    return CGammaAttack::may_be_chosen(asked, number);
}

void CGammaLandingAttack::take_settings(const CCharClassAttack* its) {
    CGammaAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaLandingAttack*>(its);
}

void CGammaLandingAttack::begins() {
    m_lands = false;
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement))) moves->go_over_to(CEnemyMovement::State::kWalking);
    if (CGammaAIComponent* const ai = gamma_of(*m_entity)) ai->m_wants_to_land = false, ai->m_landing_in = -1.0f;
}

void CGammaLandingAttack::step(float) {
    constexpr float kFar = 250.0f;
    float height = 0;
    if (m_lands || !m_its_own || !m_entity->way(Way::kAnimation) || !is_near_ground(&height)) return;
    start_action(*m_entity, (height < kFar ? m_its_own->m_end_near : m_its_own->m_end_far).c_str());
    m_lands = true;
}

bool CGammaLandingAttack::is_near_ground(float* height) const {
    const Collider* const its = collider_of(*m_entity);
    if (!its || action_goes_on(*m_entity, m_its_own->m_action)) return false;
    const Vector3 here = m_entity->place.place();
    NearestTouch first(here);
    if (!meets_below(*its, here, first)) return false;
    *height = between(first.m_touch.m_contact.m_at, here);
    return *height <= m_its_own->m_ends_from;
}

// Left out: that an interpolation part still turns it (0x005E2F40).
bool CGammaLandingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kToOneSide = 0.5f, kQuarter = std::numbers::pi_v<float> / 2;
    const bool may = CGammaAttack::may_be_chosen(asked, number);
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    if (!may || !ai || (ai->m_forced_attack.empty() && !ai->m_wants_to_land)) return false;
    const CAINavigationComponent* const navigation = navigation_of(*m_entity);
    const CAnimationComponent* const animation = animation_of(*m_entity);
    Collider* const its = collider_of(*m_entity);
    if (!navigation || !animation || !m_its_own || !its || !m_entity->way(Way::kAIAttack) || !target_of(*m_entity)) return false;
    if (!(std::fabs(navigation->m_look.x) > kToOneSide)) return false;

    Vector3 from = m_entity->place.place();
    if (const Action* const action = animation->find_action(StringId("FullBody"), m_its_own->m_action, false)) {
        const Matrix moved = animation->motion(0, action->seconds, action, false, true, kMotionPlace);
        const Vector3 angles{0, m_entity->place.angles().y > 0 ? kQuarter : -kQuarter, 0};
        const Vector3 way = turned(turn_by(angles), {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]});
        const Vector3 to = plus(from, way);
        if (g_level_shapes->m_space.test_way(kWallsAndMore, *its->m_shape, place_and_scale(from, {1, 1, 1}), {canonical(to.x - from.x), canonical(to.y - from.y)}, nullptr)) return false;
        from = to;
    }
    // The nearest to where half of its height is over that place counts.
    const Bounds3 box = its->m_shape->box(its->m_shape->m_place);
    NearestTouch first({from.x, canonical(from.y + canonical(canonical(box.most.y - box.least.y) * 0.5f)), 0});
    if (!meets_below(*its, from, first) || m_its_own->m_least_height > between(first.m_touch.m_contact.m_at, from)) return false;
    return has_room_beside(first.m_touch, *its);
}

void CGammaTakeOffAttack::begins() {
    CGammaAIComponent* const ai = gamma_of(*m_entity);
    if (!ai) return;
    ai->takes_off();
    ai->m_protects_core = true;
}

bool CGammaTakeOffAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    if (ai && ai->m_forced_attack.empty() && !ai->m_wants_to_take_off) return false;
    return CGammaAttack::may_be_chosen(asked, number);
}

bool CGammaAerialRammingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    return !(ai && is_about_to_change(*ai)) && CAerialRammingAttack::may_be_chosen(asked, number);
}

StringId CCharClassGammaStingAttack::action(const CEntity& own) const {
    const CGammaAIComponent* const ai = gamma_of(own);
    if (!ai) return m_action;
    const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    const StringId& last = ai->m_last_sting;
    const bool as_shorter = last == m_shorter, as_longer = !as_shorter && last == m_longer, as_usual = !as_shorter && !as_longer && last == m_action;
    if (as_shorter) return share < 0.5f && !m_longer.empty() ? m_longer : m_action;
    if (as_longer) return share < 0.5f && !m_shorter.empty() ? m_shorter : m_action;
    if (share < (as_usual ? 0.5f : 0.33f) && !m_shorter.empty()) return m_shorter;
    return (as_usual || share < 0.66f) && !m_longer.empty() ? m_longer : m_action;
}

void CGammaStingAttack::take_settings(const CCharClassAttack* its) {
    CGammaAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaStingAttack*>(its);
}

bool CGammaStingAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    const CGrabComponent* const holds = ai && !ai->m_is_frozen && asked.m_own ? grab_of(*asked.m_own) : nullptr;
    if (holds && m_its_own && 0 < m_its_own->m_not_after_hold && (holds->is_in_grab() ? 0.0f : holds->m_free_seconds) < m_its_own->m_not_after_hold) return false;
    return CGammaAttack::may_be_chosen(asked, number);
}

void CGammaElectrifyAttack::take_settings(const CCharClassAttack* its) {
    CElectrifyFloorAttack::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassGammaElectrifyAttack*>(its);
}

void CGammaElectrifyAttack::begins() {
    CElectrifyFloorAttack::begins();
    m_is_on = false;
    m_on_for = 0;
}

void CGammaElectrifyAttack::event_148() {
    CElectrifyFloorAttack::event_148();
    m_is_on = true;
}

void CGammaElectrifyAttack::step(float delta) {
    const CGammaAIComponent* const ai = m_entity ? gamma_of(*m_entity) : nullptr;
    if (!ai || !m_its_own) return;
    if (!ai->m_is_frozen) {
        if (!m_is_on) return;
        m_on_for = canonical(m_on_for + delta);
        if (m_on_for <= m_its_own->m_lasts) return;
    }
    if (m_entity->way(Way::kAnimation)) start_action(*m_entity, m_its_own->m_end.c_str());
}

bool CGammaElectrifyAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    static const StringId kElectrify("electrify");
    if (!CElectrifyFloorAttack::may_be_chosen(asked, number) || !m_its_own) return false;
    const CGammaAIComponent* const ai = gamma_of(*m_entity);
    const CEntity* const her = target_of(*m_entity);
    if (!ai || ai->m_is_frozen || is_about_to_change(*ai)) return false;
    if (ai->m_target_over_floor && asked.m_minds_look && her && !looks_to(*asked.m_own, *her)) return false;
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(asked.m_own->way(Way::kEnemyMovement));
    if (moves && moves->seconds_not_flying < m_its_own->m_not_before) return false;
    const auto* const hers = her ? dynamic_cast<const CPlayerMovement*>(her->way(Way::kPlayerMovement)) : nullptr;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    const Collider* const floor = colliders ? colliders->find(kElectrify) : nullptr;
    return floor && hers && hers->m_hittable && shapes_touch(*hers->m_hittable, *floor, 0);
}

}  // namespace msr::game
