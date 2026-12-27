#include "game/world/electric_mine_movement.h"

#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/reflection/declare.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/script_component.h"

namespace msr::game {

constinit CClass CCharClassAlphaElectricMineMovement::s_class = a_class<CCharClassAlphaElectricMineMovement, CCharClassProjectileMovement>("CCharClassAlphaElectricMineMovement");
constinit CClass CAlphaElectricMineMovement::s_class = a_class<CAlphaElectricMineMovement, CProjectileMovement>("CAlphaElectricMineMovement");

void CCharClassAlphaElectricMineMovement::declare(Declare<CCharClassAlphaElectricMineMovement>& d) {
    d.property<&CCharClassAlphaElectricMineMovement::m_blast_radius>("m_fExplosionRadius", 100.0f);
}

void CAlphaElectricMineMovement::pre_begin_play() {
    CProjectileMovement::pre_begin_play();
    if (auto* const life = dynamic_cast<CItemLifeComponent*>(entity->way(Way::kLife))) life->m_rule = &m_rule;
}

void CAlphaElectricMineMovement::begin_play() {
    CProjectileMovement::begin_play();
    m_begins_on = kHittablePlayer;
}

void CAlphaElectricMineMovement::renew() {
    CProjectileMovement::renew();
    m_begins_on = kHittablePlayer;
}

bool CAlphaElectricMineMovement::breaks(Hit& hit) {
    bool breaks = true;
    if (CLifeComponent* const life = entity->is_going ? nullptr : life_of(*entity)) {
        life->lose(hit.m_damage);
        breaks = !(0 < life->m_life);
    }
    const Vector3& toward = hit.m_contact.m_toward;
    const float turn = hit.m_contact.m_says & Contact::kToward ? crt::f32_atan2(toward.y, toward.x) : 0.0f;
    show_hit(hit.m_contact.m_at, {0, 0, turn}, {1, 1, 1}, StringId(""));
    return breaks;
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
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnDestroy");
}

}  // namespace msr::game
