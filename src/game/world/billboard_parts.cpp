#include "game/world/billboard_parts.h"

#include <algorithm>

#include "game/combat/damage_source.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/entity.h"
#include "game/world/swarm_controller.h"

namespace msr::game {

constinit CClass CBillboardCollisionComponent::s_class = a_class<CBillboardCollisionComponent, CCollisionComponent>("CBillboardCollisionComponent");
constinit CClass CBillboardLifeComponent::s_class = a_class<CBillboardLifeComponent, CLifeComponent>("CBillboardLifeComponent");

void CBillboardCollisionComponent::prepare() {
    if (!m_billboards) m_billboards = billboards_of(*entity);
    if (!m_controller) m_controller = swarm_controller_of(*entity);
    CCollisionComponent::prepare();
}

// FIX (A): a collider without a group stays as it is; the original reads through null.
void CBillboardCollisionComponent::step(float) {
    if (!m_billboards || !m_in_space) return;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const BillboardGroup* const group = m_billboards->group(static_cast<int32_t>(i));
        if (!group) continue;
        Collider& its = *m_rows[i].m_collider;
        its.m8A = group->m_shown && (!m_controller || m_controller->left_in(group->m_index) != 0);
        if (its.m8A && m_rows[i].m_goes_along) move_to(its, place_and_scale(group->moved_place(), {1, 1, 1}));
    }
}

void CBillboardLifeComponent::prepare() {
    static const StringId kCollision("COLLISION");
    if (!m_billboards) m_billboards = billboards_of(*entity);
    if (!m_colliders) m_colliders = dynamic_cast<CCollisionComponent*>(entity->part(kCollision));
    CLifeComponent::prepare();
}

// FIX (A): nothing without pictures, which the original reads through null.
HitResult CBillboardLifeComponent::hit(Hit& hit) {
    if (!m_colliders || !m_billboards) return HitResult::kNothing;
    return m_billboards->hit(number_of(*m_colliders, hit.m_touched), hit);
}

Passes CBillboardLifeComponent::lets_through(uint32_t kinds, const Collider*) const { return kinds & kPlasmaBeam ? Passes::kYes : Passes::kNo; }

int32_t number_of(const CCollisionComponent& part, const Collider* which) {
    const auto found = std::ranges::find_if(part.m_rows, [which](const ColliderRow& row) { return row.m_collider.get() == which; });
    return found == part.m_rows.end() ? -1 : static_cast<int32_t>(found - part.m_rows.begin());
}

int32_t group_met(const CEntity& whom, const Collider* touched) {
    const auto* const its = dynamic_cast<const CBillboardCollisionComponent*>(whom.way(Way::kCollision));
    return its ? number_of(*its, touched) : -1;
}

const BillboardGroup* group_at(const CEntity& whom, const Collider* touched) {
    CBillboardComponent* const its = billboards_of(whom);
    return its ? its->group(group_met(whom, touched)) : nullptr;
}

}  // namespace msr::game
