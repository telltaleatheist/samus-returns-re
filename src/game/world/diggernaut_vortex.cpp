#include "game/world/diggernaut_vortex.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/bomb_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"
#include "game/world/player_change.h"
#include "game/world/projectile_movement.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassManicMinerBotAbsorptionVortexAttack::s_class = a_class<CCharClassManicMinerBotAbsorptionVortexAttack, CCharClassAttack>("CCharClassManicMinerBotAbsorptionVortexAttack");
constinit CClass CManicMinerBotAbsorptionVortexAttack::s_class = a_class<CManicMinerBotAbsorptionVortexAttack, CAttack>("CManicMinerBotAbsorptionVortexAttack");

namespace {

constexpr const char* kDraws = "Manic Miner Bot Absorption Vortex";   // its action does

Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
float dot(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }
float length(const Vector3& v) { return canonical(std::sqrt(dot(v, v))); }
Vector3 hardly_one_long(const Vector3& v) { return scaled(v, canonical(1.0f / canonical(length(v) + 0.0001f))); }

// How it goes on in one step: toward the mouth, and to the line that goes straight out of it. True: it is there.
bool goes_in(const Vector3& mouth, const Vector3& ahead, const Vector3& from, float speed, float delta, Vector3& to, Vector3& way) {
    way = hardly_one_long(minus(mouth, from));
    to = plus(from, scaled(scaled(way, speed), delta));
    const Vector3 aside = minus(nearest_on_line(mouth, ahead, from), from);
    const float off = length(aside), far = canonical(speed * delta);
    to = plus(to, scaled(hardly_one_long(aside), far < off ? far : off));
    if (dot(way, minus(mouth, to)) >= 0) return false;
    to = mouth;
    return true;
}

// Whether what stands there with that radius is within the circle's and 50 more.
bool is_near(const CEntity& what, const Vector3& middle, float radius) {
    constexpr float kMore = 50.0f;
    const Vector3 off = minus(what.place.place(), middle);
    const float most = canonical(what.mC0 + canonical(radius + kMore));
    return dot(off, off) <= canonical(most * most);
}

}  // namespace

StringId CCharClassManicMinerBotAbsorptionVortexAttack::action(const CEntity& own) const {
    const CEntity* const her = target_of(own);
    return her && own.place.place().x > her->place.place().x ? m_from_left : m_from_right;
}

void CManicMinerBotAbsorptionVortexAttack::take_settings(const CCharClassAttack* its) {
    COmegaStrikes::take_settings(its);
    if (its) m_its_own = dynamic_cast<const CCharClassManicMinerBotAbsorptionVortexAttack*>(its);
}

void CManicMinerBotAbsorptionVortexAttack::begins() {
    m_done = 0;
    m_bombs.clear();
    m_missiles.clear();
    COmegaStrikes::begins();
}

void CManicMinerBotAbsorptionVortexAttack::ends() {
    COmegaStrikes::ends();
    for (const EntityHandle& each : m_bombs)
        if (CEntity* const its = each.get())
            if (auto* const bomb = dynamic_cast<CBombMovement*>(its->way(Way::kMovement))) bomb->go_off_now();
    m_bombs.clear();
    for (const EntityHandle& each : m_missiles)
        if (CEntity* const its = each.get()) game_entities().delete_later(*its);
    m_missiles.clear();
}

bool CManicMinerBotAbsorptionVortexAttack::action_ended(const Action& ended) {
    CAnimationComponent* const animation = animation_of(*m_entity);
    if (!animation || !m_its_own) return true;       // FIX (A): the original reads its settings through null
    const CCharClassManicMinerBotAbsorptionVortexAttack& its = *m_its_own;
    const bool right = ended.name == its.m_to_right;
    if (!right && !(ended.name == its.m_to_left)) return true;
    const bool goes_on = ++m_done < its.m_times;
    animation->play(goes_on ? (right ? its.m_to_left : its.m_to_right) : (right ? its.m_ends_left : its.m_ends_right));   // and back
    return goes_on;
}

// A bomb that is there goes off and hurts the machine; a missile is only gone. Once its action draws no more, what is still on its way comes half as fast again.
void CManicMinerBotAbsorptionVortexAttack::draw_in(float delta) {
    static const StringId kMouth("C01_Mouth_SKN");
    constexpr float kAhead = 200.0f, kFaster = 1.5f;
    CComponent* const model = m_bombs.empty() && m_missiles.empty() ? nullptr : m_entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix joint;
    if (!drawn || !m_its_own || !drawn->joint_place(kMouth, joint)) return;   // 0x0019DFBC. FIX (A): the original reads its settings through null
    const float speed = action_has(*m_entity, kDraws) ? m_its_own->m_speed : canonical(m_its_own->m_speed * kFaster);
    const Vector3 out = scaled({joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]}, kAhead);
    const Vector3 mouth = plus({joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]}, out), ahead = plus(mouth, out);
    Vector3 to, way;
    // FIX (A): one that is gone by now is passed over; the original still reads it
    std::erase_if(m_bombs, [&](const EntityHandle& each) {
        CEntity* const its = each.get();
        auto* const bomb = its ? dynamic_cast<CBombMovement*>(its->way(Way::kMovement)) : nullptr;
        if (!bomb || bomb->m_went_off) return false;
        const bool is_there = goes_in(mouth, ahead, its->place.place(), speed, delta, to, way);
        its->place.put_at(to);
        its->was_placed = true;
        if (is_there) bomb->go_off_now(m_entity);
        return is_there;
    });
    std::erase_if(m_missiles, [&](const EntityHandle& each) {
        CEntity* const its = each.get();
        if (!its) return false;
        const bool is_there = goes_in(mouth, ahead, its->place.place(), speed, delta, to, way);
        its->place.put_at(to);
        its->was_placed = true;
        if (is_there) game_entities().delete_later(*its);
        else its->face(angles_to(way));
        return is_there;
    });
}

// Anything of her that the collider touches will do. The ball becomes Samus first.
void CManicMinerBotAbsorptionVortexAttack::take_her(Collider& reach, const Vector3& middle) const {
    static const StringId kLeft("grabmanicminerbotsamusleft"), kRight("grabmanicminerbotsamusright"), kMiddle("grabmanicminerbotsamusmid");
    constexpr float kAside = 400.0f;
    CEntity* her = target_of(*m_entity);
    NearestTouches touches(middle);
    if (!her || !g_level_shapes->m_space.test_shape(kHittablePlayer, *reach.m_shape, reach.m_place, &touches)) return;
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Collider* const its = touches.m_touches[i].m_collider.get();
        if (!its || its->m_whose != Whose::kEntitys || its->m_part->entity != her) continue;
        const CGrabComponent* const own = grab_of(*m_entity);
        const auto* const kinds = own ? dynamic_cast<const CCharClassGrabComponent*>(own->settings) : nullptr;
        if (!kinds) continue;
        const float off = canonical(m_entity->place.place().x - her->place.place().x);
        const StringId& how = off > kAside ? kLeft : off < -kAside ? kRight : kMiddle;
        const Grab* kind = nullptr;
        for (const Grab& each : kinds->m_kinds)
            if (each.m_action == how) kind = &each;
        if (!kind) continue;
        if (her->way(Way::kMorphBallMovement)) {
            ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(), false);
            her = target_of(*m_entity);
            if (!her) return;
        }
        if (CGrabComponent* const hers = grab_of(*her)) hers->ask(*kind, *m_entity);
    }
}

void CManicMinerBotAbsorptionVortexAttack::step(float delta) {
    static const StringId kReach("absorptionvortex");
    draw_in(delta);
    ScenarioEntities* const level = game_entities().m_scenario;
    const CEntity* const her = action_has(*m_entity, kDraws) ? target_of(*m_entity) : nullptr;
    auto* const colliders = her && g_level_shapes && level ? dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision)) : nullptr;
    Collider* const reach = colliders ? colliders->find_kind(kReach) : nullptr;
    const auto* const circle = reach ? dynamic_cast<const CircleShape*>(reach->m_shape.get()) : nullptr;
    if (!circle) return;
    const Matrix whole = product(reach->m_place, circle->m_place);   // 0x001FDFD0
    const Vector3 middle{whole.rows[0][3], whole.rows[1][3], whole.rows[2][3]};
    const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement));
    if (!ball || ball->moves_as != BallWay::kHolds) take_her(*reach, middle);
    for (CBombMovement* const bomb : level->m_bombs) {
        if (bomb->m_is_held || bomb->m_went_off || !is_near(*bomb->entity, middle, circle->m_radius)) continue;
        bomb->m_is_held = true;
        m_bombs.emplace_back(bomb->entity);
    }
    for (CMissileMovement* const missile : level->m_missiles) {
        if (missile->m_stands_still || missile->m_bounces || !is_near(*missile->entity, middle, circle->m_radius)) continue;
        missile->m_stands_still = true;
        m_missiles.emplace_back(missile->entity);
    }
}

}  // namespace msr::game
