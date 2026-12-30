#include "game/behavior/larva_behaviors.h"

#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/behavior/node_values.h"
#include "game/behavior/target_conditions.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/attack_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/ai_steering.h"
#include "game/world/entity_lists.h"
#include "game/world/frozen_component.h"
#include "game/world/held_player.h"
#include "game/world/larva_ai.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_joint.h"
#include "game/world/nav_search.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using enum BehaviorStatus;
using crt::canonical;
using plane::xy;

constinit CClass CFollowTargetAction::s_class = a_class<CFollowTargetAction, CGotoAction>("CFollowTargetAction");
constinit CClass CCanMetroidAttackCondition::s_class = a_class<CCanMetroidAttackCondition, CBaseCondition>("CCanMetroidAttackCondition");
constinit CClass CForceRelaxWhenTargetIsClose::s_class = a_class<CForceRelaxWhenTargetIsClose, CBaseAction>("CForceRelaxWhenTargetIsClose");
constinit CClass CHasAttackOrderCondition::s_class = a_class<CHasAttackOrderCondition, CBaseCondition>("CHasAttackOrderCondition");

void CFollowTargetAction::declare(Declare<CFollowTargetAction>& d) {
    using C = CFollowTargetAction;
    d.field<&C::m_change_after>("m_fTimeToChangePath", 10.0f);
    d.field<&C::m_joint>("m_sBoneToAttach", "");
    d.field<&C::m_damage>("m_sDamageID", "fDamageMetroidDefault");
    d.field<&C::m_hurts_every>("m_fTimeToApplyDamage", 0.5f);
    d.field<&C::m_first_speed>("m_fSpeedMultiplierWhenFollow", 2.5f);
    d.field<&C::m_first_change>("m_fAcelerationWhenFollow", 7.0f);
    d.field<&C::m_speed_draining>("m_fSpeedMultiplierWhenSucking", 25.0f);
    d.field<&C::m_above>("m_fVerticalTargetOffset", 50.0f);
    d.field<&C::m_above_without_joint>("m_fVerticalOffsetWhenNoBone", 17.0f);
    d.field<&C::m_ignores_bombs>("m_fTimeIgnoringBombs", 1.5f);
    d.field<&C::m_is_ready>("m_bShouldStartWithoutPreparation", false);
    d.field<&C::m_is_ready_name>("m_sShouldStartWithoutPreparation", "");
    d.field<&C::m_grows_after>("m_fTimeToImproveWhenInFrustum", 0.0f);
}

void CCanMetroidAttackCondition::declare(Declare<CCanMetroidAttackCondition>& d) {
    d.field<&CCanMetroidAttackCondition::m_in_view_for>("m_fTimeInFrustum", 1.0f);
    d.field<&CCanMetroidAttackCondition::m_in_view_for_name>("m_sTimeInFrustum", "");
}

namespace {

constexpr uint16_t kFollowersKeepOff = 0x80;         // the layer of what they keep off as they follow her

CAINavigationComponent* goes_by(const CEntity* entity) { return ai_of(entity) ? navigation_of(*entity) : nullptr; }

// Its navigation's, while that is the one that it goes by.
const SteeringMode* steering_of(const CAINavigationComponent& navigation) { return dynamic_cast<const SteeringMode*>(navigation.mode()); }

NavigationOrder to_stand(CEntity& entity) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{entity.place.angles().y > 0 ? 1.0f : -1.0f, 0, 0};
    order.how_much = 0.0f;
    order.place = entity.place.place();
    return order;
}

float keeps_off_walls(const CEnemyMovement& movement) { return canonical(movement.half_side() + 10.0f); }

bool goes_through_blocks(const CEntity* entity) {
    const CAIComponent* const ai = ai_of(entity);
    return ai && ai->own() && ai->own()->m_through_blocks;
}

CLarvaMetroidLifeComponent* larva_life_of(const CEntity& larva) { return dynamic_cast<CLarvaMetroidLifeComponent*>(larva.way(Way::kLife)); }

float squared_between(const CEntity& a, const CEntity& b) {
    const Vector3 &one = a.place.place(), &other = b.place.place();
    const float x = canonical(one.x - other.x), y = canonical(one.y - other.y), z = canonical(one.z - other.z);
    return x * x + y * y + z * z;
}

// As the original compares it.
bool is_near(const CEntity& a, const CEntity& b) {
    constexpr int32_t kNear = 0x461C4000;            // 100, squared
    return plane::whole(squared_between(a, b)) < kNear;
}

bool was_found(const CEntity& larva) {
    const CSpawnPointComponent* const point = point_of(larva);
    bool its = false;
    if (g_game) g_game->m_board.get(section_of_level(), StringId((std::string("entity_") + (point ? point->group() : "") + "_discovered").c_str()), &its);
    return its;
}

}  // namespace

void CFollowTargetAction::begin() {
    CAIComponent* const ai = ai_of(m_entity);
    m_hit = Hit();
    m_hit.m_kinds = kAbsorbing;
    m_hit.m_without_reaction = true;
    m_hit.m_damage_name = m_damage;
    m_hit.m_damage = attack_damage(m_damage.c_str());
    if (ai) {
        m_speed = 0;
        m_goal = {0, 0};
        m_state = State::kBegins;
        bool is_ready = m_is_ready;
        find_flag(m_entity, m_is_ready_name, &is_ready);
        start_action(*m_entity, is_ready ? "run" : "runinit");
    }
    if (m_entity && !was_found(*m_entity)) is_found(*m_entity);
    if (auto* const larva = dynamic_cast<CMetroidAIComponent*>(ai)) larva->m_is_after_her = true;
}

BehaviorStatus CFollowTargetAction::run(float delta) {
    if (m_heeds_no_bomb > 0) m_heeds_no_bomb = canonical(m_heeds_no_bomb - delta);
    if (m_state == State::kBegins) set_off();
    const CEntity* const target = target_of(*m_entity);
    const CEntity* const holds = holds_player();
    if (target && m_state == State::kFollows) {
        if (holds) begin_to_circle();
        else if (is_near(*target, *m_entity)) take_hold();
    } else if (m_state == State::kCircles && !holds) {
        m_turns_first = true;
        set_off();
    } else if (m_state == State::kDrains && holds && holds != m_entity) {
        let_go(false);
        begin_to_circle();
    }
    if (m_state == State::kFollows) follow(delta);
    else if (m_state == State::kDrains) drain(delta);
    else if (m_state == State::kCircles) circle(delta);
    return kRunning;
}

void CFollowTargetAction::begin_to_circle() {
    constexpr uint16_t kCirclersKeepOff = 0xA0;
    m_state = State::kCircles;
    m_speed_now = m_first_speed, m_change_now = m_first_change;
    m_for = m_circles_for = 0;
    m_keeps_off = kCirclersKeepOff;
}

// It hurts her at once.
void CFollowTargetAction::take_hold() {
    start_action(*m_entity, "runend");
    m_state = State::kDrains;
    m_speed = m_first_speed;
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const ball = player ? dynamic_cast<CMorphBallMovement*>(player->way(Way::kMorphBallMovement)) : nullptr) ball->taken_hold_of();
    m_since_hurt = m_hurts_every;
    if (auto* const life = larva_life_of(*m_entity)) life->was_bombed();
    m_entity->drift_factor = 1.0f;
    hold_player(true);
}

void CFollowTargetAction::let_go(bool hit) {
    start_action(*m_entity, hit ? "impact" : "relax");
    set_holder(nullptr);
    hold_player(false);
    if (m_entity->actor_class) m_entity->drift_factor = m_entity->actor_class->mE8;
}

// It stays at that joint of hers, or over her when she has none, as the ball.
void CFollowTargetAction::drain(float delta) {
    constexpr float kFasterBySecond = 10.0f;
    constexpr int32_t kThere = 0x44610000;           // 30, squared
    static const StringId kAtJoint("absorb"), kOverHer("absorbwithoutbone");
    if (auto* const life = larva_life_of(*m_entity); life && life->was_bombed() && m_heeds_no_bomb <= 0) return let_go(true);
    hold_player(true);
    CAINavigationComponent* const navigation = goes_by(m_entity);
    CEntity* const target = target_of(*m_entity);
    if (navigation && target) {
        Vector3 to = target->place.place();
        if (m_entity->way(Way::kAnimation)) {
            if (!action_has(*m_entity, "Absorb")) start_action(*m_entity, "runend");
            const bool drains = action_goes_on(*m_entity, kAtJoint) || action_goes_on(*m_entity, kOverHer);
            const bool at_joint = *m_joint.c_str() && target->way(Way::kModelUpdater) && place_of_joint(*target, StringId(m_joint.c_str()), &to);
            if (!at_joint) to.y = canonical(to.y + m_above_without_joint);
            if (drains) start_action(*m_entity, at_joint ? kAtJoint.c_str() : kOverHer.c_str(), kOnlyAfter);
            to.y = canonical(to.y + m_above);
            set_holder(m_entity);
            if (drains || plane::whole(squared_between(*target, *m_entity)) <= kThere) {
                m_speed = m_speed_draining;
            } else {
                m_speed = canonical(m_speed + canonical(delta * kFasterBySecond));
                if (m_speed <= m_first_speed) m_speed = m_first_speed;
                else if (m_speed_draining <= m_speed) m_speed = m_speed_draining;
            }
        }
        NavigationOrder order;
        order.kind = NavigationOrder::Kind::kStand;
        order.look = Vector3{0, 0, 0};
        order.how_much = m_speed;
        order.place = to;
        navigation->order(order, true);
    }
    m_since_hurt = canonical(m_since_hurt + delta);
    if (m_hurts_every <= m_since_hurt && !is_drain_put_off()) {
        if (target) hurt(*target);
        m_since_hurt = 0;
    }
}

void CFollowTargetAction::hurt(CEntity& her) {
    auto* const life = dynamic_cast<CLifeComponent*>(her.way(Way::kLife));
    if (!life) return;
    Hit hit = m_hit;
    auto* const own = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));   // FIX (A): the original reads through null
    hit.m_touched = own ? own->find_marked(0x80) : nullptr;   // its own, not that of who is hit
    hit.m_by = m_entity;
    const Vector3 &from = m_entity->place.place(), &at = her.place.place();
    const float x = canonical(from.x - at.x), y = canonical(from.y - at.y), z = canonical(from.z - at.z);
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) + 0x1.a36e2ep-14f));
    const Vector3 way{canonical(x * by), canonical(y * by), canonical(z * by)};
    hit.m_edge = ShapeListener::kNoEdge;
    hit.m_contact = {at, way, {-way.x, -way.y, -way.z}, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    life->hit(hit);
}

// Up and down, and to and fro, over her. The farther the faster.
void CFollowTargetAction::circle(float delta) {
    constexpr float kOver = 250.0f, kNear = 1.5f;
    constexpr int32_t kFar = 0x48742400, kThere = 0x461C4000;   // 500 and 100, squared
    const CEntity* const target = target_of(*m_entity);
    if (!target) return;
    m_circles_for = canonical(m_circles_for + delta);
    Vector2 to = xy(target->place.place());
    to.y = canonical(canonical(kOver + canonical(crt::f32_sin(canonical(m_circles_for * 3.0f)) * 50.0f)) + to.y);
    to.x = canonical(to.x + canonical(crt::f32_sin(canonical(m_circles_for * 1.2f)) * 200.0f));
    const Vector2 way = plane::minus(to, xy(m_entity->place.place()));
    const int32_t square = plane::whole(plane::dot(way, way));
    const bool is_far = kFar < square;
    m_speed = is_far ? m_speed_now : kNear;
    m_change_a_second = is_far ? m_change_now : square <= kThere ? 0.0f : 1.0f;
    go_to(to);
}

bool CFollowTargetAction::find_way_there(const Vector2& from, float radius, bool through_blocks) {
    const std::vector<Vector2> found = find_way(*g_nav_mesh, radius, from, m_goal, through_blocks);
    if (found.empty()) return false;
    m_way.lines.assign(1, {});
    for (const Vector2& each : found) m_way.lines[0].push_back(plane::flat(each));
    return true;
}

// FIX (A): in a level without a file of its polygons there is no way, here and in go_to(); the original reads through null.
void CFollowTargetAction::set_off() {
    m_state = State::kFollows;
    m_speed_now = m_first_speed, m_change_now = m_first_change;
    m_for = 0;
    m_keeps_off = kFollowersKeepOff;
    start_action(*m_entity, "runinit");
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (navigation) navigation->order(to_stand(*m_entity), true);
    const CEnemyMovement* const movement = enemy_movement_of(m_entity);
    if (!target_of(*m_entity) || !movement || !g_nav_mesh) return;
    const Vector2 here = xy(m_entity->place.place());
    const bool through_blocks = goes_through_blocks(m_entity);
    m_own_polygon = g_nav_mesh->polygon_at(here, through_blocks);
    m_goal_polygon = g_nav_mesh->polygon_at(m_goal, through_blocks);
    if (!find_way_there(here, keeps_off_walls(*movement), through_blocks) || !navigation) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    order.follow.path = &m_way;
    order.follow.type = PathOrder::Type::kOnce;
    say_how(order);
    navigation->order(order, true);
}

void CFollowTargetAction::follow(float delta) {
    constexpr float kTurnsBackBelow = 0.3f;
    constexpr int32_t kOutOfView = 0x3FC00000;       // 1.5 seconds
    if (m_turns_first && action_goes_on(*m_entity, StringId("runinit"))) return;
    m_turns_first = false;
    const CAIComponent* const ai = ai_of(m_entity);
    const CAINavigationComponent* const navigation = goes_by(m_entity);
    const SteeringMode* const steers = navigation ? steering_of(*navigation) : nullptr;
    if (steers && steers->turns_back(kTurnsBackBelow)) start_action(*m_entity, "runinit");
    const CEntity* const target = target_of(*m_entity);
    if (!target || !ai) return;
    if (plane::whole(ai->m_off_screen_for) < kOutOfView) {
        m_for = canonical(m_for + delta);
        if (const float over = canonical(m_for - m_grows_after); m_grows_after < m_for) {
            m_speed_now = canonical(m_first_speed + over * 0.06f);
            m_change_now = canonical(m_first_change + over * 0.58f);
        }
    }
    m_speed = m_speed_now, m_change_a_second = m_change_now;
    go_to(xy(target->place.place()));
}

void CFollowTargetAction::say_how(NavigationOrder& order) const {
    constexpr float kFar = 40000.0f;                 // 200, squared
    order.how_much = m_speed;
    order.follow.change_a_second = m_change_a_second;
    SteerOrder& its = order.steer;
    its.turns_back_by = 3.0f, its.turns_back_below = 0.3f, its.turns_at_once = false;
    its.keeps_off = true, its.keeps_off_beyond = kFar, its.keeps_off_by = 2.0f;
    its.brakes_before = true, its.brakes_within = kFar, its.brakes_by = 3.0f;
    its.keeps_off_others = true, its.keeps_off_others_by = 30.0f, its.others = m_keeps_off;
    its.ends = false, its.stops_at_last = false;
    const CAINavigationComponent* const navigation = goes_by(m_entity);
    const SteeringMode* const steers = navigation ? steering_of(*navigation) : nullptr;
    const LevelPath* const path = steers ? steers->m_follow.path.value_or(nullptr) : nullptr;
    const bool is_straight = path && !path->lines.empty() && !m_way.lines.empty() && m_way.lines[0].size() == 2;
    order.follow.reached_at = is_straight ? 20.0f : 50.0f;
}

// The one that it has is kept while the goal stays in one polygon, and it is in another.
void CFollowTargetAction::go_to(const Vector2& there) {
    const CAIComponent* const ai = ai_of(m_entity);
    CAINavigationComponent* const navigation = goes_by(m_entity);
    if (!navigation) return;
    NavigationOrder how;
    how.kind = NavigationOrder::Kind::kSteer;
    say_how(how);
    navigation->order(how, false);
    const SteeringMode* const steers = steering_of(*navigation);
    const bool at_last = steers && steers->goes_to_last();
    const CEntity* const target = target_of(*m_entity);
    if (!target || !ai->own() || !g_nav_mesh) return;
    const bool through_blocks = goes_through_blocks(m_entity);
    const Vector2 here = xy(m_entity->place.place());
    m_own_polygon = g_nav_mesh->polygon_at(here, through_blocks);
    Vector3 joint;
    const bool has_joint = *m_joint.c_str() && target->way(Way::kModelUpdater) && place_of_joint(*target, StringId(m_joint.c_str()), &joint);
    const float above = has_joint ? m_above : canonical(m_above_without_joint + m_above);
    m_goal = {there.x, canonical(there.y + above)};
    uint16_t polygon = g_nav_mesh->polygon_at(m_goal, through_blocks);
    if (polygon == NavMesh::kNowhere) {
        m_goal.y = canonical(m_goal.y - above);
        polygon = g_nav_mesh->polygon_at(m_goal, through_blocks);
    }
    if (!at_last && (!steers || steers->m_follow.path.value_or(nullptr)) && m_goal_polygon == polygon && m_own_polygon != polygon && m_own_polygon != NavMesh::kNowhere) return;
    const CEnemyMovement* const movement = enemy_movement_of(m_entity);
    m_goal_polygon = polygon;
    if (!find_way_there(here, movement ? keeps_off_walls(*movement) : 0.0f, through_blocks)) return;
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kSteer;
    order.follow.path = &m_way;
    order.follow.type = PathOrder::Type::kOnce;
    say_how(order);
    navigation->order(order, true);
}

void CFollowTargetAction::ends(BehaviorStatus) {
    if (!m_entity) return;                           // FIX (A): the original reads through null
    if (m_state == State::kDrains) let_go(false);
    if (m_entity->actor_class) m_entity->drift_factor = m_entity->actor_class->mE8;
    if (CAINavigationComponent* const navigation = goes_by(m_entity)) {
        NavigationOrder stops;
        stops.kind = NavigationOrder::Kind::kSteer;
        stops.how_much = 0.0f;
        stops.follow.change_a_second = 0.0f;
        stops.steer.turns_back_by = 3.0f;
        navigation->order(stops, true);
        navigation->order(to_stand(*m_entity), true);
    }
    if (CEnemyMovement* const movement = enemy_movement_of(m_entity)) movement->real_speed = {0, 0, 0}, movement->real_speed_length = 0;
    const auto plays = [this](const char* action) { return action_goes_on(*m_entity, StringId(action)); };
    if (m_entity->way(Way::kAnimation) && !plays("impact") && !plays("frozen") && !plays("leftpush") && !plays("rightpush")) start_action(*m_entity, "relax", kOnlyAfter);
    m_state = State::kBegins;
    if (auto* const larva = dynamic_cast<CMetroidAIComponent*>(ai_of(m_entity))) larva->m_is_after_her = false;
}

bool CCanMetroidAttackCondition::sees_player() const {
    constexpr uint32_t kStopsSight = 0x09;
    const CEntity* const player = game_entities().m_player.get();
    if (!m_entity->group || !g_level_shapes || !player) return false;   // FIX (A): without a player the original reads through null
    const Vector2 from = xy(m_entity->place.place()), to = xy(player->place.place());
    return !g_level_shapes->m_space.test_line(kStopsSight, {from, to, plane::minus(to, from)}, nullptr);
}

bool CCanMetroidAttackCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    if (!ai) return false;
    CIsTargetInsideSpawnPointShapeCondition is_inside;
    is_inside.m_entity = m_entity;
    if (!is_inside.holds()) return false;
    if (const CEntity* const target = target_of(*m_entity); target && is_near(*target, *m_entity)) return true;
    float seconds = m_in_view_for;
    if (!m_in_view_for_name.empty()) find_number(m_entity, m_in_view_for_name, &seconds);
    return ai->m_on_screen_for > seconds && sees_player();
}

BehaviorStatus CForceRelaxWhenTargetIsClose::run(float) {
    const CEntity* const target = target_of(*m_entity);
    if (!target || !is_near(*target, *m_entity) || !m_entity->way(Way::kAnimation)) return kRunning;
    const CFrozenComponent* const freezes = frozen_of(*m_entity);
    if (!action_goes_on(*m_entity, StringId("death")) && !action_has(*m_entity, "Stunned") && freezes && !freezes->is_frozen()) start_action(*m_entity, "relax", kOnlyAfter);
    return kRunning;
}

bool CHasAttackOrderCondition::holds() const {
    const CAIComponent* const ai = ai_of(m_entity);
    return ai && ai->m_chosen;
}

}  // namespace msr::game
