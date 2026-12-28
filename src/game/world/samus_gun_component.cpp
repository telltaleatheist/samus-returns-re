// What her charge does in a spin. docs/attacks.md, "What Samus does in a spin".
#include <algorithm>

#include "crt/arm_float.h"
#include "game/collision/find_contact.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"

namespace msr::game {
namespace {

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

}  // namespace

constinit CClass CSamusGunComponent::s_class = a_class<CSamusGunComponent, CGunComponent>("CSamusGunComponent");

// @ 0x0034C95C
void CSamusGunComponent::declare(Declare<CSamusGunComponent>& d) {
    d.field<&CSamusGunComponent::m_spin_effect>("m_sSpinAttackFX", "spinattack");
    d.field<&CSamusGunComponent::m_screw_effect>("m_sScrewAttackFX", "screwattack");
}

bool CSamusGunComponent::is_in_spin() const { return entity->way(Way::kSamusMovement) && action_has(*entity, "Spin Jump"); }

void CSamusGunComponent::renew() {
    CGunComponent::renew();
    if (m_charged_spin) end_charged_spin();
}

// Its effect stays as it is: whoever resets her switches them off.
void CSamusGunComponent::player_is_reset(Blackboard& kept) {
    CGunComponent::player_is_reset(kept);
    m_charged_spin = false;
}

void CSamusGunComponent::end_charged_spin() {
    m_charged_spin = false;
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(m_spin_effect, false, false);   // FIX (A): the original reads through null
}

void CSamusGunComponent::color_spin(HeldEffect& effect) const {
    ParticleSystem* const its = effect.m_object.particles();
    const CGun* const gun = in_use();
    if (!its || !gun || its->m_materials.empty()) return;   // FIX (A): the original reads through null
    const float color[4] = {gun->m_color[0], gun->m_color[1], gun->m_color[2], std::clamp(its->m_materials[0].m_mix[0][3], 0.0f, 1.0f)};
    for (uint32_t i = 0; i < its->m_materials.size(); ++i) its->set_mix_color(i, 0, color);
}

// With the Screw Attack she never has it. Left out: the ability that fires in bursts, which fires from here at a full charge.
void CSamusGunComponent::step_charge(float delta) {
    CGunComponent::step_charge(delta);
    if (!is_full() || m_charged_spin || !is_in_spin()) return;
    const auto* const items = dynamic_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    if (!items || !(items->amount(StringId("ITEM_SCREW_ATTACK")) < 1)) return;
    m_charged_spin = true;
    CFXComponent* const effects = effects_of(*entity);
    HeldEffect* const its = effects ? effects->effect(m_spin_effect) : nullptr;
    if (!its) return;                                // FIX (A): the original reads through null
    color_spin(*its);
    its->set_on(true);
}

// As the spin ends the charge stays. Whoever attacks by touch is met through its own attack, which asks meets(); one that doesn't isn't struck.
// Left out: the Screw Attack, and that the game's +0x130 forbids it (docs/movement.md).
void CSamusGunComponent::step(float delta) {
    CGunComponent::step(delta);
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!m_charged_spin || !colliders) return;
    if (!is_in_spin()) return end_charged_spin();
    static const StringId kKind("spinattack");
    Collider* const hers = colliders->find_kind(kKind);
    if (!hers || !hers->m_shape || !g_level_shapes) return;   // FIX (A): the original reads through null
    NearestOfEach touches({hers->m_place.rows[0][3], hers->m_place.rows[1][3], hers->m_place.rows[2][3]});
    g_level_shapes->m_space.test_shape(kHittableEnemyNoAutoaim | kHittableEnemy, *hers->m_shape, hers->m_place, &touches);
    for (uint32_t i = 0; i < touches.m_count; ++i) {
        const Touch& touch = touches.m_touches[i];
        Collider* const its = touch.m_collider.get();
        CEntity* const who = its && its->m_part ? its->m_part->entity : nullptr;
        if (!who || who->is_going) continue;         // FIX (A): the original reads through null
        if (const CLifeComponent* const life = life_of(*who); life && life->is_dead()) continue;
        auto* const attack = dynamic_cast<CAttackComponent*>(who->way(Way::kAttack));
        if (attack && attack->touched(*entity, touch, its, false) == HitResult::kHurt && m_charged_spin) end_charged_spin(), end_charge(false);
    }
}

// One blow takes the whole charge. Who lives on, or takes no harm, throws her out of the spin.
HitResult CSamusGunComponent::meets(CEntity* who, const Touch& touch) {
    if (!is_in_spin()) return HitResult::kCannotBeHurt;
    const HitResult result = strike(who, touch);
    const bool stops_her = result == HitResult::kSurvived || result == HitResult::kNoHarm;
    if (m_charged_spin && (stops_her || result == HitResult::kHurt)) {
        end_charge(false);
        end_charged_spin();
        if (stops_her) {
            static const StringId kFalls("fall"), kStands("relax");
            const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
            if (CAnimationComponent* const plays = animation_of(*entity)) plays->play(moves && moves->in_air ? kFalls : kStands, -1, kOnlyAfter);   // FIX (A): the same
        }
    }
    return stops_her ? result : HitResult::kCannotBeHurt;
}

HitResult CSamusGunComponent::strike(CEntity* who, const Touch& touch) {
    const CGun* const gun = in_use();
    CLifeComponent* const life = who ? life_of(*who) : nullptr;
    if (!life || !gun) return HitResult::kNothing;   // FIX (A): the original reads a gun through null
    if (life->lets_through(gun->kinds(), touch.m_collider.get()) == Passes::kUnmet) return HitResult::kNothing;
    Hit hit;
    hit.m_damage = crt::canonical(gun->damage() * gun->charged_factor());
    hit.m_by = entity;
    hit.m_touched = touch.m_collider.get();
    hit.m_contact.m_at = touch.m_contact.m_at;
    hit.m_contact.m_toward = {0, 1, 0};              // *0x00790338
    hit.m_contact.m_normal = touch.m_contact.m_normal;
    hit.m_contact.m_says = Contact::kAt | Contact::kToward | Contact::kNormal;
    hit.m_kinds = gun->kinds() | (is_full() ? kChargeBeam : 0) | (m_charged_spin ? kSpinAttack : 0);
    const HitResult result = life->hit(hit);
    return result == HitResult::kHurt && is_full() && life->m_life > 0 ? HitResult::kSurvived : result;
}

}  // namespace msr::game
