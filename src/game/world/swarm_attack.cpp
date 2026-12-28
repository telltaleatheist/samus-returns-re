#include "game/world/swarm_attack.h"

#include "crt/arm_float.h"
#include "game/combat/hit.h"
#include "game/reflection/declare.h"
#include "game/world/billboard_parts.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/swarm_controller.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassSwarmAttackComponent::s_class = a_class<CCharClassSwarmAttackComponent, CCharClassAttackComponent>("CCharClassSwarmAttackComponent");
constinit CClass CSwarmAttackComponent::s_class = a_class<CSwarmAttackComponent, CAttackComponent>("CSwarmAttackComponent");

void CCharClassSwarmAttackComponent::declare(Declare<CCharClassSwarmAttackComponent>& d) {
    d.property<&CCharClassSwarmAttackComponent::m_most_damage>("m_fMaxDamage", 0.0f);
}

void CSwarmAttackComponent::take_settings(CCharClassComponent* given, bool its_own) {
    CAttackComponent::take_settings(given, its_own);
    m_own = dynamic_cast<const CCharClassSwarmAttackComponent*>(given);   // FIX (A): the original takes any for one of that class
}

void CSwarmAttackComponent::prepare() {
    if (!m_controller) m_controller = swarm_controller_of(*entity);
    CAttackComponent::prepare();
}

// A damage that isn't a number becomes the most.
HitResult CSwarmAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (hit.m_by_collider && m_controller && m_own && colliders) {
        const auto left = static_cast<uint32_t>(m_controller->left_in(number_of(*colliders, hit.m_by_collider)));
        const float all = canonical(hit.m_damage * static_cast<float>(left));
        hit.m_damage = all < m_own->m_most_damage ? all : m_own->m_most_damage;
    }
    return CAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
