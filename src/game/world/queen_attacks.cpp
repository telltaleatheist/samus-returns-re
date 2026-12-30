#include "game/world/queen_attacks.h"

#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/edges.h"
#include "game/collision/polygon_tests.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/held_player.h"
#include "game/world/projectile_movement.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassQueenAttack::s_class = a_class<CCharClassQueenAttack, CCharClassAttack>("CCharClassQueenAttack");
constinit CClass CCharClassQueenCrushingAttack::s_class = a_class<CCharClassQueenCrushingAttack, CCharClassQueenAttack>("CCharClassQueenCrushingAttack");
constinit CClass CCharClassQueenNothingAttack::s_class = a_class<CCharClassQueenNothingAttack, CCharClassQueenAttack>("CCharClassQueenNothingAttack");
constinit CClass CCharClassQueenPlasmaArcAttack::s_class = a_class<CCharClassQueenPlasmaArcAttack, CCharClassTrailAttack>("CCharClassQueenPlasmaArcAttack");
constinit CClass CCharClassQueenPlasmaBallsAttack::s_class = a_class<CCharClassQueenPlasmaBallsAttack, CCharClassQueenAttack>("CCharClassQueenPlasmaBallsAttack");
constinit CClass CCharClassQueenRoarAttack::s_class = a_class<CCharClassQueenRoarAttack, CCharClassQueenAttack>("CCharClassQueenRoarAttack");
constinit CClass CCharClassQueenShakingJumpAttack::s_class = a_class<CCharClassQueenShakingJumpAttack, CCharClassQueenAttack>("CCharClassQueenShakingJumpAttack");
constinit CClass CCharClassQueenShortAssaultAttack::s_class = a_class<CCharClassQueenShortAssaultAttack, CCharClassQueenAttack>("CCharClassQueenShortAssaultAttack");
constinit CClass CCharClassQueenWalkBackAttack::s_class = a_class<CCharClassQueenWalkBackAttack, CCharClassQueenAttack>("CCharClassQueenWalkBackAttack");
constinit CClass CCharClassQueenWalkFrontAttack::s_class = a_class<CCharClassQueenWalkFrontAttack, CCharClassQueenAttack>("CCharClassQueenWalkFrontAttack");
constinit CClass CQueenAttack::s_class = a_class<CQueenAttack, CAttack>("CQueenAttack");
constinit CClass CQueenCrushingAttack::s_class = a_class<CQueenCrushingAttack, CQueenAttack>("CQueenCrushingAttack");
constinit CClass CQueenNothingAttack::s_class = a_class<CQueenNothingAttack, CQueenAttack>("CQueenNothingAttack");
constinit CClass CQueenPlasmaArcAttack::s_class = a_class<CQueenPlasmaArcAttack, CTrailAttack>("CQueenPlasmaArcAttack");
constinit CClass CQueenPlasmaBallsAttack::s_class = a_class<CQueenPlasmaBallsAttack, CQueenAttack>("CQueenPlasmaBallsAttack");
constinit CClass CQueenRoarAttack::s_class = a_class<CQueenRoarAttack, CQueenAttack>("CQueenRoarAttack");
constinit CClass CQueenShakingJumpAttack::s_class = a_class<CQueenShakingJumpAttack, CQueenAttack>("CQueenShakingJumpAttack");
constinit CClass CQueenShortAssaultAttack::s_class = a_class<CQueenShortAssaultAttack, CQueenAttack>("CQueenShortAssaultAttack");
constinit CClass CQueenWalkBackAttack::s_class = a_class<CQueenWalkBackAttack, CQueenAttack>("CQueenWalkBackAttack");
constinit CClass CQueenWalkFrontAttack::s_class = a_class<CQueenWalkFrontAttack, CQueenAttack>("CQueenWalkFrontAttack");

namespace {

constexpr float kLevel = 0.95f;                      // a normal's height from which on it is a floor's
constexpr float kFeet = 400;                         // so far her feet are below her place

CQueenAIComponent* queen_of(const CEntity& entity) { return dynamic_cast<CQueenAIComponent*>(entity.way(Way::kAI)); }

// The ball, while the Spider Ball holds it on to something.
const CMorphBallMovement* holding_ball(const CEntity* her) {
    const auto* const ball = her ? dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)) : nullptr;
    return ball && ball->moves_as == BallWay::kHolds ? ball : nullptr;
}

int32_t normal_y(const Touch& of) { return plane::whole(of.m_contact.m_normal.y); }
float ahead_of(const CEntity& own, const CEntity& her) { return canonical(her.place.place().x - own.place.place().x); }
float over_feet(const CEntity& own, const CEntity& her) { return canonical(her.place.place().y - canonical(own.place.place().y - kFeet)); }

}  // namespace

float CCharClassQueenCrushingAttack::least_distance(const CEntity& own) const {
    const CQueenAIComponent* const queen = queen_of(own);
    return queen && queen->m_ahead == 1 ? -1.0f : m_least_distance;
}

float CCharClassQueenCrushingAttack::most_distance(const CEntity& own) const {
    const CQueenAIComponent* const queen = queen_of(own);
    return queen && queen->m_ahead == 1 ? -1.0f : m_most_distance;
}

void CQueenAttack::take_settings(const CCharClassAttack* its) {
    m_its = its;
    if (its) m_queens = dynamic_cast<const CCharClassQueenAttack*>(its);
}

bool CQueenAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    using From = CCharClassQueenAttack::From;
    if (const CQueenAIComponent* const queen = queen_of(*m_entity)) {
        if (m_queens->m_from == From::kBack && queen->m_ahead != 0) return false;
        if (m_queens->m_from == From::kAhead && queen->m_ahead != 1) return false;
    }
    return CAttack::may_be_chosen(asked, preset);
}

// FIX (A), here and in CQueenWalkFrontAttack: no, without a target; the original reads through null.
bool CQueenCrushingAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CEntity* const her = target_of(*m_entity);
    if (!her || !(canonical(m_entity->place.place().y - her->place.place().y) > 0)) return false;
    if (const auto* const ball = holding_ball(her); ball && normal_y(ball->kept_touch) < plane::whole(kLevel) && plane::whole(over_feet(*m_entity, *her)) > plane::whole(175.0f)) return false;
    return CQueenAttack::may_be_chosen(asked, preset);
}

void CQueenNothingAttack::begins() {
    const CQueenAIComponent* const queen = queen_of(*m_entity);
    if (queen && queen->m_combos.m_attack && queen->m_combos.m_attack->m_attack == this) m_left = queen->m_combos.m_attack->m_seconds;
}

void CQueenNothingAttack::step(float delta) {
    const CQueenAIComponent* const queen = queen_of(*m_entity);
    m_left = canonical(m_left - delta);
    if (m_left <= 0 || (queen && plane::whole(queen->m_combos.m_since_hit) > plane::whole(0.3f))) start_action(*m_entity, "relax", 2);
}

void CQueenPlasmaArcAttack::take_settings(const CCharClassAttack* its) {
    CTrailAttack::take_settings(its);
    if (its) m_arc = dynamic_cast<const CCharClassQueenPlasmaArcAttack*>(its);
}

bool CQueenPlasmaArcAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    using Goes = CCharClassQueenPlasmaArcAttack::Goes;
    constexpr float kNearWall = 2100, kMiddle = 450, kUnderCeiling = 830;
    if (const CQueenAIComponent* const queen = queen_of(*m_entity); queen && queen->m_ahead != 0) return false;
    if (const CEntity* const her = m_arc->m_is_single ? target_of(*m_entity) : nullptr) {
        const auto* const holding = holding_ball(her);
        const int32_t ahead = plane::whole(ahead_of(*m_entity, *her)), above = plane::whole(over_feet(*m_entity, *her));
        switch (m_arc->m_goes) {
            case Goes::kFloor:
                if (holding && normal_y(holding->kept_touch) < plane::whole(kLevel)) return false;
                break;
            case Goes::kCeiling:
                if (above < plane::whole(kUnderCeiling) || !her->way(Way::kMorphBallMovement)) return false;
                break;
            case Goes::kCeilingToWall: {
                const auto* const samus = dynamic_cast<const CSamusMovement*>(her->way(Way::kSamusMovement));
                if (!samus || !action_has(*her, "Spin Jump") || plane::whole(samus->seconds_in_air) <= plane::whole(1.0f)) return false;
                break;
            }
            case Goes::kWallUp:
                if (ahead < plane::whole(kNearWall) || above <= plane::whole(kMiddle) || !holding) return false;
                break;
            case Goes::kWallDown:
                if (ahead < plane::whole(kNearWall) || above > plane::whole(kMiddle) || !holding) return false;
                break;
            default: break;
        }
    }
    return CAttack::may_be_chosen(asked, preset);
}

bool CQueenPlasmaBallsAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CQueenAIComponent* const queen = queen_of(*m_entity);
    return !(queen && queen->m_balls.get()) && CQueenAttack::may_be_chosen(asked, preset);
}

bool CQueenRoarAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CQueenAIComponent* const queen = queen_of(*m_entity);
    const CEntity* const her = queen && queen->m_arcs.empty() ? target_of(*m_entity) : nullptr;
    if (her && plane::whole(ahead_of(*m_entity, *her)) > plane::whole(1900.0f)) return false;
    return CQueenAttack::may_be_chosen(asked, preset);
}

void CQueenRoarAttack::take_settings(const CCharClassAttack* its) {
    CQueenAttack::take_settings(its);
    if (its) m_roar = dynamic_cast<const CCharClassQueenRoarAttack*>(its);
}

namespace {

constexpr float kLeft = -std::numbers::pi_v<float> / 2;

// One of the level's shapes, if it is a single polygon.
const PolygonsShape* roar_shape(const char* name) {
    const LevelShape* const its = level_shape(name);
    const auto* const shape = its ? dynamic_cast<const PolygonsShape*>(its->shape.get()) : nullptr;
    return shape && shape->m_polygons.size() == 1 ? shape : nullptr;
}

bool is_in(const PolygonsShape& shape, const CEntity& entity) {
    const Vector3 at = entity.place.place();
    return one_polygon_holds(shape, {at.x, at.y});
}

CMissileMovement* missile_of(const EntityHandle& handle) {
    const CEntity* const entity = handle.get();
    return entity ? dynamic_cast<CMissileMovement*>(entity->way(Way::kMovement)) : nullptr;
}

// From now on it tumbles, and is gone with the end of that action.
template <class Angles> void blow_away(CMissileMovement& missile, Angles angles) {
    if (!missile.entity->way(Way::kAnimation) || !start_action(*missile.entity, "blownaway")) return;
    missile.entity->face(angles());
    missile.show_effects(false);
}

}  // namespace

void CQueenRoarAttack::begins() {
    m_seconds = 0;
    m_caught.clear();
}

void CQueenRoarAttack::ends() {
    set_wind(false);
    blow_caught_away();
}

// She roars for as long as the combo says, or for half a second after Samus was hit.
void CQueenRoarAttack::step(float delta) {
    if (m_entity->way(Way::kAnimation) && action_has(*m_entity, "Queen Roar Attack")) {
        constexpr float kNear = 0x1.4f8b58p-17f;     // 1e-5
        if (canonical(m_seconds - kNear) <= 0 && 0 <= canonical(m_seconds + kNear)) set_wind(true);
        m_seconds = canonical(m_seconds + delta);
        const CQueenAIComponent* const queen = queen_of(*m_entity);
        const float wanted = queen && queen->m_combos.m_attack ? queen->m_combos.m_attack->m_seconds : 0;
        const bool over = queen && ((wanted > 0 && wanted <= m_seconds) || plane::whole(queen->m_combos.m_since_hit) > plane::whole(0.5f));
        if (over && start_action(*m_entity, m_roar->m_ends.c_str())) ends();
    }
    if (wind_blows_for() >= 0) catch_missiles();
    slow_caught(delta);
}

// Those that don't fly away from her: all before her mouth, and farther off those that don't fly level.
void CQueenRoarAttack::catch_missiles() {
    const PolygonsShape *const near_her = roar_shape("LS_QueenRoar"), *const all = roar_shape("LS_QueenRoarAll");
    ScenarioEntities* const level = game_entities().m_scenario;
    if (!near_her || !all || !level) return;
    for (CMissileMovement* const missile : level->m_missiles) {
        if (missile->m_stands_still || missile->m_bounces) continue;
        const Vector3 way = missile->m_velocity;
        const float squared = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
        if (plane::whole(squared) <= plane::whole(10000.0f)) continue;
        const float level_way = canonical(-canonical(way.x * canonical(1.0f / canonical(canonical(std::sqrt(squared)) + 0x1.a36e2ep-14f))));   // 1e-4
        if (!(level_way > -0.2f)) continue;
        const bool close = is_in(*near_her, *missile->entity);
        if (!close && !(level_way < 0.6f && is_in(*all, *missile->entity))) continue;
        missile->m_stands_still = true;
        m_caught.push_back({EntityHandle(missile->entity), way, 0, close ? 2.0f : 1.0f});
    }
}

// Each until it hardly moves or comes before her mouth.
void CQueenRoarAttack::slow_caught(float delta) {
    const PolygonsShape* const mouth = m_caught.empty() ? nullptr : roar_shape("LS_QueenRoarMouth");
    if (!mouth) return;
    std::erase_if(m_caught, [&](Caught& each) {
        CMissileMovement* const missile = missile_of(each.m_missile);
        if (!missile) return true;                   // FIX (A): the original keeps a plain pointer
        each.m_seconds = canonical(each.m_seconds + delta);
        const float lost = canonical(each.m_seconds * each.m_slows), left = canonical(1.0f - (lost < 1 ? lost : 1.0f));
        const Vector3 now{canonical(each.m_velocity.x * left), canonical(each.m_velocity.y * left), canonical(each.m_velocity.z * left)};
        const bool reaches = is_in(*mouth, *missile->entity);
        const Vector3 at = missile->entity->place.place();
        missile->entity->place.put_at({canonical(at.x + canonical(now.x * delta)), canonical(at.y + canonical(now.y * delta)), canonical(at.z + canonical(now.z * delta))});
        missile->entity->was_placed = true;
        const auto moves = [](float along) { return canonical(along - 0x1.0624dep-10f) > 0 || canonical(along + 0x1.0624dep-10f) < 0; };   // 0.001
        if ((moves(now.x) || moves(now.y) || moves(now.z)) && !reaches) return false;
        blow_away(*missile, [] {
            const float share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
            return Vector3{0, kLeft, canonical(0x1.70a3d8p-3f + canonical(share * 0x1.eb852p-4f))};   // 0.18 and up to 0.12 more
        });
        return true;
    });
}

void CQueenRoarAttack::blow_caught_away() {
    for (const Caught& each : m_caught)
        if (CMissileMovement* const missile = missile_of(each.m_missile)) blow_away(*missile, [&] { return Vector3{0, missile->entity->place.angles().y < 0 ? kLeft : -kLeft, 0}; });
    m_caught.clear();
}

// Her landing shakes off a Spider Ball, and one who spins in the air.
void CQueenShakingJumpAttack::event_148() {
    if (!m_entity->way(Way::kAI)) return;
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const ball = player ? dynamic_cast<CMorphBallMovement*>(player->way(Way::kMorphBallMovement)) : nullptr) ball->shaken_off();
    const CEntity* const her = target_of(*m_entity);
    if (auto* const moves = her ? dynamic_cast<CPlayerMovement*>(her->way(Way::kSamusMovement)) : nullptr; moves && action_has(*her, "Spin Jump")) {
        start_action(*her, "fall", kOnlyAfter);
        moves->set_speed({0, 0, 0});
    }
}

void CQueenShakingJumpAttack::take_settings(const CCharClassAttack* its) {
    CQueenAttack::take_settings(its);
    if (its) m_jump = dynamic_cast<const CCharClassQueenShakingJumpAttack*>(its);
}

bool CQueenShakingJumpAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CEntity* const her = target_of(*m_entity);
    if (const auto* const ball = holding_ball(her)) {
        if (normal_y(ball->kept_touch) > plane::whole(kLevel)) return false;
    } else if (m_jump->m_ceiling || !her || !her->way(Way::kSamusMovement) || !action_has(*her, "Spin Jump")) {
        return false;
    }
    if (m_jump->m_ceiling && her && plane::whole(ahead_of(*m_entity, *her)) >= plane::whole(2150.0f)) return false;
    return CQueenAttack::may_be_chosen(asked, preset);
}

void CQueenShortAssaultAttack::begins() {
    if (CQueenAIComponent* const queen = queen_of(*m_entity)) ++queen->m_ahead;
}

bool CQueenShortAssaultAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    const CQueenAIComponent* const queen = queen_of(*m_entity);
    return !(queen && queen->m_ahead != 0) && CQueenAttack::may_be_chosen(asked, preset);
}

void CQueenWalkBackAttack::begins() {
    if (CQueenAIComponent* const queen = queen_of(*m_entity); queen && queen->m_ahead > 0) --queen->m_ahead;
}

void CQueenWalkFrontAttack::begins() {
    if (CQueenAIComponent* const queen = queen_of(*m_entity)) ++queen->m_ahead;
}

bool CQueenWalkFrontAttack::may_be_chosen(const AttackAsked& asked, int32_t preset) const {
    static const StringId kWalkBack("WALKBACK");
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    if (ai && !ai->m_done.empty() && (ai->m_done.end() - 1)->m_attack->name() == kWalkBack) return false;
    const CEntity* const her = target_of(*m_entity);
    if (!her) return false;
    if (canonical(m_entity->place.place().y - her->place.place().y) <= 0) {
        const auto* const ball = holding_ball(her);
        if (!ball || normal_y(ball->ground) > plane::whole(kLevel)) return false;
    }
    return CQueenAttack::may_be_chosen(asked, preset);
}

}  // namespace msr::game
