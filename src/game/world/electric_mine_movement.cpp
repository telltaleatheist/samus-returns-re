#include "game/world/electric_mine_movement.h"

#include <vector>

#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/alpha_ai.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/script_component.h"

namespace msr::game {

constinit CClass CCharClassAlphaElectricMineMovement::s_class = a_class<CCharClassAlphaElectricMineMovement, CCharClassProjectileMovement>("CCharClassAlphaElectricMineMovement");
constinit CClass CAlphaElectricMineMovement::s_class = a_class<CAlphaElectricMineMovement, CProjectileMovement>("CAlphaElectricMineMovement");

constinit CClass CCharClassAlphaGiantElectricMineMovement::s_class =
    a_class<CCharClassAlphaGiantElectricMineMovement, CCharClassProjectileMovement>("CCharClassAlphaGiantElectricMineMovement");
constinit CClass CAlphaGiantElectricMineMovement::s_class = a_class<CAlphaGiantElectricMineMovement, CProjectileMovement>("CAlphaGiantElectricMineMovement");

namespace {
void ask_in(const CEntity& mine, BreakRule& rule) {
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(mine.way(Way::kLife))) life->m_rule = &rule;
}
void tell(const CEntity& mine, const char* function) {
    if (CScriptComponent* const script = script_of(mine)) script->call_own(function);
}
}  // namespace

bool MineRule::breaks(Hit& hit) {
    bool breaks = true;
    if (CLifeComponent* const life = its->entity->is_going ? nullptr : life_of(*its->entity)) {
        life->lose(hit.m_damage);
        breaks = !(0 < life->m_life);
    }
    const Vector3& toward = hit.m_contact.m_toward;
    const float turn = hit.m_contact.m_says & Contact::kToward ? crt::f32_atan2(toward.y, toward.x) : 0.0f;
    its->show_hit(hit.m_contact.m_at, {0, 0, turn}, {1, 1, 1}, StringId(""));
    return breaks;
}

void CCharClassAlphaElectricMineMovement::declare(Declare<CCharClassAlphaElectricMineMovement>& d) {
    d.property<&CCharClassAlphaElectricMineMovement::m_blast_radius>("m_fExplosionRadius", 100.0f);
}

void CAlphaElectricMineMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    ask_in(*entity, m_rule);
}

void CAlphaElectricMineMovement::begin_play() {
    CProjectileMovement::begin_play();
    m_begins_on = kHittablePlayer;
}

void CAlphaElectricMineMovement::renew() {
    CProjectileMovement::renew();
    m_begins_on = kHittablePlayer;
}

bool CAlphaElectricMineMovement::hit_entity(const Touch&, CEntity& whom) {
    const CLifeComponent* const life = m_shooter.get() == &whom ? nullptr : life_of(whom);
    if (!life || life->cannot_be_hurt()) return false;
    go_off(&whom);
    return true;
}

bool CAlphaElectricMineMovement::hit_blocks(const Touch&) {
    go_off(nullptr);
    return true;
}

bool CAlphaElectricMineMovement::hit_wall(const Touch&) {
    go_off(nullptr);
    return true;
}

void CAlphaElectricMineMovement::go_off(CEntity* whom) {
    if (whom) hurt(*whom);
    const auto* const its = dynamic_cast<const CCharClassAlphaElectricMineMovement*>(settings);
    if (g_level_shapes && its) {                     // FIX (A): without its settings the original reads through null
        const Vector3 at = entity->place.place();
        CircleShape circle;
        circle.m_middle = {at.x, at.y};
        circle.m_radius = its->m_blast_radius;
        EightTouches touches;
        g_level_shapes->m_space.test_shape(layers(), circle, place_and_scale({0, 0, 0}, {1, 1, 1}), &touches);
        for (uint32_t i = 0; i < touches.m_count; ++i) {
            const Collider* const met = touches.m_touches[i].m_collider.get();
            CEntity* const near = met && met->m_whose == Whose::kEntitys && met->m_part ? met->m_part->entity : nullptr;
            if (near && near != whom) hurt(*near);
        }
    }
    show_hit(entity->place.place(), entity->place.angles(), {1, 1, 1}, StringId(""));
    tell(*entity, "OnDestroy");
}

void CCharClassAlphaGiantElectricMineMovement::declare(Declare<CCharClassAlphaGiantElectricMineMovement>& d) {
    d.property<&CCharClassAlphaGiantElectricMineMovement::m_blast_radius>("m_fExplosionRadius", 100.0f);
}

CBaseAlphaAIComponent* CAlphaGiantElectricMineMovement::who_left_it() const {
    const CEntity* const whose = m_shooter.get();
    return whose ? dynamic_cast<CBaseAlphaAIComponent*>(whose->way(Way::kAI)) : nullptr;
}

void CAlphaGiantElectricMineMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    ask_in(*entity, m_rule);
}

void CAlphaGiantElectricMineMovement::begin_play() {
    CProjectileMovement::begin_play();
    m_begins_on = kHittablePlayer;
    if (CBaseAlphaAIComponent* const ai = who_left_it()) ai->m_giant_mine = EntityHandle(entity);
}

void CAlphaGiantElectricMineMovement::renew() {
    CProjectileMovement::renew();
    m_begins_on = kHittablePlayer;
    m_has_floor = m_is_down = false;
    m_floor = 0;
    m_area = {};
}

void CAlphaGiantElectricMineMovement::put_away() {
    ElectricGround& ground = shared_effects().m_electric_ground;
    ground.hide();
    ground.m_taken = false;
    if (CBaseAlphaAIComponent* const ai = who_left_it(); ai && ai->m_giant_mine.get() == entity) ai->m_giant_mine = {};
    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->remove(StringId("damage"));
}

void CAlphaGiantElectricMineMovement::take_step(float delta) {
    if (m_is_down) return;
    CProjectileMovement::take_step(delta);
    const Vector3 here = entity->place.place();
    if (entity->is_going || !m_has_floor || !(here.y < m_floor)) return;
    entity->put_at({here.x, m_floor, here.z});
    m_is_down = true;
    tell(*entity, "OnFloorExplosion");

    std::vector<Vector2> line;
    for (uint32_t i = 0; i < m_area.m_surface && i < m_area.m_outline.m_corners.size(); ++i) line.push_back(m_area.m_outline.m_corners.begin()[i].at);
    std::vector<Vector3> places;
    add_places(here.z, 1.0f, line.data(), uint32_t(line.size()), places);
    shared_effects().m_electric_ground.show(1.0f, places, {1.0f, 0.3f, 0.0f, 1.0f});

    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) {
        static const StringId kIts("damage");
        Collider& its = colliders->add(kIts, kIts, kDamage, "POLYCOLLECTION2D");
        auto& shape = static_cast<PolygonsShape&>(*its.m_shape);
        shape.m_polygons.append(m_area.m_outline);
        shape.m_bounds_are_old = true;
        its.m_bounds_are_old = true;
        its.m8A = true;                              // as it is already: whoever makes one switches it on (in 0x0035E4B4)
    }
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) {
        effects->activate(StringId("wave"), false, false);
        effects->enable(StringId("bolttage"), true, true);
        effects->activate(StringId("bolttage"), true, false);
        if (entity->seconds_left < 0) entity->seconds_left = m_goes_after;   // 0x00593180
    }
}

bool CAlphaGiantElectricMineMovement::hit_entity(const Touch&, CEntity& whom) {
    const CLifeComponent* const life = m_shooter.get() == &whom ? nullptr : life_of(whom);
    if (!life || life->cannot_be_hurt()) return false;
    hurt(whom);
    show_hit(entity->place.place(), entity->place.angles(), {1, 1, 1}, StringId(""));
    tell(*entity, "OnDestroy");
    return true;
}

}  // namespace msr::game
