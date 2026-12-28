#include "game/world/damage_component.h"

#include <algorithm>
#include <vector>

#include "game/base/memory_stream.h"
#include "game/collision/find_contact.h"
#include "game/reflection/declare.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"

namespace msr::game {

constinit CClass CDamageComponent::s_class = a_class<CDamageComponent, CComponent>("CDamageComponent");

void CDamageComponent::declare(Declare<CDamageComponent>& d) { d.told<&CDamageComponent::set_layers>("DamageValues", "ssffff"); }

void CDamageComponent::set_layers(MemoryStream& given) {
    char text[3][MemoryStream::kText + 1] = {};
    given.move_to(0);
    for (auto& each : text)
        if (given.has_more()) given.read_text(each);
    if (text[0][0]) m_own_layers = layers_of(text[0]);
    if (text[1][0]) m_their_layers = layers_of(text[1]);
    if (text[2][0]) m_name = StringId(text[2]);
}

// Who has hurt her isn't asked again in the same step, whichever of their colliders touch which of hers. One who is dead hurts nobody, unless she only reacts to hits.
// While she spins with a full charge nothing on an enemy's hittable layers is asked here: her gun part meets those.
void CDamageComponent::step(float delta) {
    CComponent::step(delta);
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!colliders || !g_level_shapes) return;       // FIX (A): the original reads through null
    const CLifeComponent* const own = life_of(*entity);
    const auto* const spins = dynamic_cast<const CSamusGunComponent*>(entity->way(Way::kGun));
    std::vector<const CEntity*> done;
    for (Collider* const its : colliders->all_marked(m_own_layers)) {
        if (!its->m_shape) continue;                 // FIX (A): the same
        NearestOfEach touches({its->m_place.rows[0][3], its->m_place.rows[1][3], its->m_place.rows[2][3]});
        g_level_shapes->m_space.test_shape(m_their_layers, *its->m_shape, its->m_place, &touches);
        for (uint32_t i = 0; i < touches.m_count; ++i) {
            const Touch& touch = touches.m_touches[i];
            const Collider* const other = touch.m_collider.get();
            CEntity* const who = other && other->m_part ? other->m_part->entity : nullptr;
            if (other && other->m_layers & (kHittableEnemy | kHittableEnemyNoAutoaim) && spins && spins->has_charged_spin()) continue;
            if (!who || std::ranges::find(done, who) != done.end() || who->is_going) continue;
            if (const CLifeComponent* const life = life_of(*who); life && life->is_dead() && !(own && own->m_only_reacts)) continue;
            auto* const attack = dynamic_cast<CAttackComponent*>(who->way(Way::kAttack));
            if (!attack) continue;
            const HitResult result = attack->touched(*entity, touch, its, false);
            if (result == HitResult::kHurt || result == HitResult(4)) done.push_back(who);
        }
    }
}

}  // namespace msr::game
