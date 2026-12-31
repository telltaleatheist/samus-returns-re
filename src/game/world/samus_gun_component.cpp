// What her charge and the Screw Attack do in a spin. docs/attacks.md, "What Samus does in a spin".
#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "game/collision/find_contact.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/billboard_parts.h"
#include "game/world/blocks.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/energy_wave.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/gun_component.h"
#include "game/world/held_player.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/robot_ai.h"

namespace msr::game {
namespace {

const StringId& screw_loop() { static const StringId kLoop("actors/samus/screwattack_loop.wav"); return kLoop; }
int32_t whole(float value) { return std::bit_cast<int32_t>(value); }   // the original compares some numbers so, which only differs for what isn't a number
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
    if (m_screw) end_screw();
    m_struck.clear();
}

void CSamusGunComponent::stops_playing(CEntity* next) {
    if (m_screw) end_screw();
    CGunComponent::stops_playing(next);
}

// Its effect stays as it is: whoever resets her switches them off. The Screw Attack goes on.
void CSamusGunComponent::player_is_reset(Blackboard& kept) {
    CGunComponent::player_is_reset(kept);
    m_charged_spin = false;
}

void CSamusGunComponent::cutscene_begins() {
    if (m_screw) end_screw();
    CGunComponent::cutscene_begins();
}

void CSamusGunComponent::let_go_of_grapple(bool at_once) {
    const auto* const gun = dynamic_cast<const CGrappleBeamGun*>(in_use());
    CGrappleBeamComponent* const beam = gun ? gun->beam() : nullptr;
    if (!beam || beam->rests()) return;
    beam->let_go();
    if (at_once) beam->rest();
}

void CSamusGunComponent::end_charged_spin() {
    m_charged_spin = false;
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(m_spin_effect, false, false);   // FIX (A): the original reads through null
}

// In a spin that begins before its sound has faded, that one goes on fading, and begins anew only then.
void CSamusGunComponent::end_screw() {
    m_screw = false;
    m_struck.clear();
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(m_screw_effect, false, false);   // FIX (A): the same
    end_sound_of(*entity, screw_loop(), 0.4f);
}

void CSamusGunComponent::sound_screw() {
    if (!sound_is_heard(m_screw_sound)) m_screw_sound = sound_of(*entity, screw_loop(), {.volume = 0.8f, .near = 500, .far = 2000, .pitch = 0.8f, .fade_in = 0.5f, .loops = true});
}

void CSamusGunComponent::color_spin(HeldEffect& effect) const {
    ParticleSystem* const its = effect.m_object.particles();
    const CGun* const gun = in_use();
    if (!its || !gun || its->m_materials.empty()) return;   // FIX (A): the original reads through null
    const float color[4] = {gun->m_color[0], gun->m_color[1], gun->m_color[2], std::clamp(its->m_materials[0].m_mix[0][3], 0.0f, 1.0f)};
    for (uint32_t i = 0; i < its->m_materials.size(); ++i) its->set_mix_color(i, 0, color);
}

// FIX (A): the original reads through null at a group that isn't there or has no gun.
CPrimaryGun* CSamusGunComponent::first_of(size_t group) const { return group < m_groups.size() && !m_groups[group].empty() ? m_groups[group][0].get() : nullptr; }

void CSamusGunComponent::burst_begins() {
    const CGun* const fired = in_use();
    m_ice_comes_back = m_gun && m_gun == first_of(1);
    if (m_ice_comes_back && first_of(0)) select(first_of(0)->m_name);
    if (fired && fired->m_bursts) hold_charge(false);
    choose_kind();
    g_game->m_burst_listeners.tell();
}

// With the Grapple Beam, which the third group has, she keeps that.
void CSamusGunComponent::burst_ends() {
    const CGun* const fired = in_use();
    if (m_ice_comes_back && m_gun != first_of(2) && first_of(1)) select(first_of(1)->m_name);
    m_ice_comes_back = false;
    if (fired && fired->m_bursts) hold_charge(false);
    choose_kind();
    g_game->m_burst_listeners.tell();
}

void CSamusGunComponent::take(CGun& gun, bool tells) {
    CGunComponent::take(gun, tells);
    if (CAbilityEnergyWave* const burst = beam_burst_of_player()) burst->gun_taken(gun);
}

// With the Screw Attack she never has a charged spin. In the Beam Burst a held button fires from here, in every step or every few.
void CSamusGunComponent::step_charge(float delta) {
    CGunComponent::step_charge(delta);
    if (!is_full()) return;
    if (!m_charged_spin && is_in_spin()) begin_charged_spin();
    const CGun* const gun = mB0 == FireKind::kBurst ? in_use() : nullptr;
    if (!gun) return;
    const int32_t between = gun->m_burst_rate < 0 ? CTunableSamusGunComponent::s_tunable.boost_burst_rate_of_fire : gun->m_burst_rate;
    if (m_until_burst_shot == 0) shoot(m_uses_first);
    m_until_burst_shot = m_until_burst_shot > 0 ? m_until_burst_shot - 1 : between;
}

void CSamusGunComponent::begin_charged_spin() {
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
// While a Metroid drains her nobody is struck.
void CSamusGunComponent::step(float delta) {
    CGunComponent::step(delta);
    const auto* const items = dynamic_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    if (items && whole(items->amount(StringId("ITEM_SCREW_ATTACK"))) >= whole(1.0f)) {
        if (m_charged_spin) end_charged_spin();
        if (!m_screw && is_in_spin()) {
            m_screw = true;
            if (CFXComponent* const effects = effects_of(*entity)) effects->enable(m_screw_effect, true, true);   // FIX (A): the same
            sound_screw();
        }
    }
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!strikes_in_spin() || !colliders) return;
    if (m_screw) {                                   // the longer it lasts, the higher it sounds
        sound_screw();
        if (const auto* const its = look_at_sound(m_screw_sound)) {
            const float pitch = crt::canonical(its->pitch + crt::canonical(delta * 2.0f));
            set_sound_pitch(m_screw_sound, pitch <= 0.2f ? 0.2f : pitch >= 1.2f ? 1.2f : pitch);
        }
    }
    if (!is_in_spin()) {
        if (m_charged_spin) end_charged_spin();
        if (m_screw) end_screw();
        return;
    }
    static const StringId kKind("spinattack");
    Collider* const hers = colliders->find_kind(kKind);
    if (!hers || !hers->m_shape || !g_level_shapes || holds_player()) return;   // FIX (A): the original reads through null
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

// One blow takes the whole charge. Who lives on, or takes no harm, throws her out of the spin. With the Screw Attack nobody whom she meets hurts her.
HitResult CSamusGunComponent::meets(CEntity* who, const Touch& touch) {
    if (!is_in_spin()) return HitResult::kCannotBeHurt;
    const HitResult result = strike(who, touch);
    if (m_screw && result != HitResult::kHurt && (result == HitResult::kNothing || !bounces_off(*who, result, touch))) return HitResult::kCannotBeHurt;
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

// She bounces off one that lives on, still in her spin. A boss, one with a shield and one that takes no harm end the spin's attack, but for what flies at her: that hits her and ends.
bool CSamusGunComponent::bounces_off(CEntity& who, HitResult result, const Touch& touch) {
    if (result == HitResult::kNoHarm || result == HitResult::kCannotBeHurt || shield_of(who) || dynamic_cast<const CBossAIComponent*>(who.way(Way::kAI))) {
        if (auto* const flies = dynamic_cast<CProjectileMovement*>(who.way(Way::kMovement))) {
            if (!who.is_going && flies->hit_entity(touch, *entity)) game_entities().delete_later(who);
        } else if (m_screw) {
            end_screw();
        }
        return false;
    }
    if (auto* const moves = static_cast<CPlayerMovement*>(entity->way(Way::kSamusMovement))) {
        const bool to_left = crt::canonical(entity->place.place().x - who.place.place().x) < 0;
        moves->thrown({to_left ? -1300.0f : 1300.0f, 1500, 0}, &who);
        moves->m220 = 0.2f;
        moves->look = {to_left ? -1.0f : 1.0f, 0, 0};
    }
    if (auto* const robot = dynamic_cast<CRobotAIComponent*>(who.way(Way::kAI))) robot->bumped(*entity, Hit{});
    else if (auto* const attack = dynamic_cast<CAttackComponent*>(who.way(Way::kAttack))) attack->has_hurt();
    return true;
}

// Nobody is struck twice within a fifth of a second, a swarm's groups each for itself.
bool CSamusGunComponent::struck_just_now(CEntity& who, const Collider* its) {
    const float now = g_game->m_game_time;
    const int32_t group = group_met(who, its);
    for (const Struck& each : m_struck)
        if (each.m_whom.get() == &who && each.m_group == group && whole(crt::canonical(now - each.m_at)) < whole(0.2f)) return true;
    m_struck.push_back({EntityHandle(&who), group, now});
    return false;
}

// The Screw Attack reaches only whose own collider was touched, not one that touches her otherwise.
HitResult CSamusGunComponent::strike(CEntity* who, const Touch& touch) {
    if (m_screw) {
        const Collider* const its = touch.m_collider.get();
        if (!who || !its || !its->m_part || its->m_part->entity != who || struck_just_now(*who, its)) return HitResult::kNothing;
    }
    const CGun* const gun = in_use();
    CLifeComponent* const life = who ? life_of(*who) : nullptr;
    if (!life || !gun) return HitResult::kNothing;   // FIX (A): the original reads a gun through null
    if (life->lets_through(gun->kinds(), touch.m_collider.get()) == Passes::kUnmet) return HitResult::kNothing;
    Hit hit;
    hit.m_damage = m_screw ? CTunableSamusGunComponent::s_tunable.screw_attack_damage : crt::canonical(gun->damage() * gun->charged_factor());
    hit.m_by = entity;
    hit.m_touched = touch.m_collider.get();
    hit.m_contact.m_at = touch.m_contact.m_at;
    hit.m_contact.m_toward = {0, 1, 0};              // *0x00790338
    hit.m_contact.m_normal = touch.m_contact.m_normal;
    hit.m_contact.m_says = Contact::kAt | Contact::kToward | Contact::kNormal;
    hit.m_kinds = m_screw ? kScrewAttack : gun->kinds() | (is_full() ? kChargeBeam : 0) | (m_charged_spin ? kSpinAttack : 0);
    const HitResult result = life->hit(hit);
    return result == HitResult::kHurt && (m_screw || is_full()) && life->m_life > 0 ? HitResult::kSurvived : result;
}

bool CSamusGunComponent::breaks(BlockKind kind) const {
    return m_screw && (kind == BlockKind::kPowerBeam || kind == BlockKind::kUndefined || kind == BlockKind::kScrewAttack);
}

bool CSamusGunComponent::would_break(const Touch& touch) const {
    const Block* const block = find_block(touch);
    return block && breaks(block->m_kind);
}

bool CSamusGunComponent::break_block(const Touch& touch) const {
    Block* const block = find_block(touch);
    if (!block || !breaks(block->m_kind)) return false;
    g_level_blocks->set_state(*block, BlockState::kBroken, false);
    return true;
}

}  // namespace msr::game
