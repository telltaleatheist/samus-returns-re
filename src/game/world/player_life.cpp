#include "game/world/player_life.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CPlayerLifeComponent::s_class = a_class<CPlayerLifeComponent, CCharacterLifeComponent>("CPlayerLifeComponent");

namespace {

CInventoryComponent* items_of(const CEntity* entity) { return entity ? static_cast<CInventoryComponent*>(entity->way(Way::kInventory)) : nullptr; }

}  // namespace

// @ 0x00383308
void CPlayerLifeComponent::declare(Declare<CPlayerLifeComponent>& d) {
    using C = CPlayerLifeComponent;
    d.field<&C::m_safe_for>("m_fImpactInvulnerableTime", 1.5f);
    d.field<&C::m_hard_action>("m_sImpactHardAnim", "");
    d.field<&C::m_hard_effect>("m_sHardImpactFX", "system/fx/hits/hardimpact.bcptl");
}

void CPlayerLifeComponent::begins_to_play(CEntity*) { m_state = State::kAlive; }

// Left out: what +0xBC of the original's has, a start point, to which she is put.
void CPlayerLifeComponent::player_is_reset(Blackboard&) {
    m_reset_left = 0.25f;
    take_from_items();
    if (auto* const moves = static_cast<CMovementComponent*>(entity->way(Way::kPlayerMovement))) moves->stop(true);
    if (auto* const input = static_cast<CInputComponent*>(entity->way(Way::kInput))) input->forget_all();
    if (auto* const hers = static_cast<CSamusMovement*>(entity->way(Way::kSamusMovement))) {
        if (!hers->on_ground) hers->on_ground = true, hers->ground_changed();
        if (hers->in_air) hers->in_air = false, hers->air_changed();
    }
    if (auto* const aim = static_cast<CAimComponent*>(entity->way(Way::kAim))) aim->forget();
    if (auto* const animation = static_cast<CAnimationComponent*>(entity->way(Way::kAnimation))) animation->play(animation->m_default, -1.0f, 1);
}

void CPlayerLifeComponent::level_changed() {
    CCharacterLifeComponent::level_changed();
    m_not_hurt_for = 0;
}

void CPlayerLifeComponent::step(float delta) {
    if (m_reset_left > 0) {
        m_reset_left = canonical(m_reset_left - delta);
        if (m_reset_left <= 0) m_reset_left = 0, m_cannot_be_hurt = false;
    }
    CCharacterLifeComponent::step(delta);
}

int32_t CPlayerLifeComponent::call(FunctionCall& given) {
    static const StringId kTanks("CurrentTanks");
    if (given.m30 || given.function != kTanks) return CCharacterLifeComponent::call(given);
    return given.arguments.write(&m_tanks, sizeof m_tanks) != 0;
}

// Left out: whoever is told of it (+0x16B0 of the game's object).
void CPlayerLifeComponent::set_life(float life, bool) {
    static const StringId kLife("ITEM_CURRENT_LIFE");
    constexpr float kNear = 0x1.4f8b58p-17f;                     // 1e-5
    if (canonical(life - kNear) <= m_life && canonical(life + kNear) >= m_life) return;
    CCharacterLifeComponent::set_life(life, true);
    m_tanks = std::max(crt::to_s32(canonical(m_life / m_tank)), 0);
    if (CInventoryComponent* const items = items_of(entity)) items->set(kLife, m_life);
}

void CPlayerLifeComponent::set_most(float most) {
    static const StringId kMost("ITEM_MAX_LIFE");
    m_most = most;
    set_life(m_life < most ? m_life : most, true);
    m_most_tanks = crt::to_s32(canonical(m_most / m_tank));
    if (CInventoryComponent* const items = items_of(entity)) items->set(kMost, m_most);
}

void CPlayerLifeComponent::die(bool with_action, bool) {
    if (is_dead()) return;
    m_life = 0;
    Hit hit;
    hit.m_without_action = !with_action;
    set_state(State::kDead, &hit);
    if (auto* const moves = static_cast<CMovementComponent*>(entity->way(Way::kPlayerMovement))) moves->set_speed({0, 0, 0}), moves->stop(true);
    m_cannot_be_hurt = true;
}

// Gravity Suit first, then Varia Suit. Neither makes poison weaker.
float CPlayerLifeComponent::factor(uint32_t kinds, bool* never) const {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kVaria("ITEM_VARIA_SUIT");
    const CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    const CInventoryComponent* const items = items_of(entity);
    *never = false;
    if (items && items->amount(kGravity) > 0) {
        *never = kinds & (kHeat | kLava | kFleechSwarm);
        return kinds & kPoison ? 1.0f : numbers.gravity_suit_damage_factor;
    }
    if (items && items->amount(kVaria) > 0) {
        *never = kinds & kHeat;
        return kinds & kPoison ? 1.0f : numbers.varia_suit_damage_factor;
    }
    return 1.0f;
}

// Left out: the ball's Spider Boost, which hurts who hits it (+0xE4); her abilities, of which some keep a hit off or answer it (0x005B7620, 0x003099DC), and the Energy Shield
// (0x005A4760); that who is frozen doesn't hurt her (its +0x1B4); that in the ball with both ways shut nothing at all counts as with her; that who holds her (+0x184) matters;
// that she becomes the ball by the tag "Convert To Mb On Damage" (0x001F2074); what scripts and others hear (0x002C19B8, +0x1750 of the game's object); and what comes of no life with "Ignore Death".
HitResult CPlayerLifeComponent::hit(Hit& hit) {
    constexpr uint32_t kOfLevels = kSpikes | kBrambles | kHeat | kPoison | kLava | kFleechSwarm;
    const CTunablePlayerLifeComponent& numbers = CTunablePlayerLifeComponent::s_tunable;
    if (!(hit.m_kinds & kOfLevels)) {
        if (g_game->m_fusion) hit.m_damage = canonical(hit.m_damage * numbers.fusion_damage_factor);
        else if (g_game->m_hard) hit.m_damage = canonical(hit.m_damage * numbers.hard_mode_damage_factor);
    }
    bool never = false;
    const float suits = factor(hit.m_kinds, &never);
    if (never) return HitResult::kCannotBeHurt;
    if (suits != 1.0f) hit.m_damage = canonical(hit.m_damage * suits);

    if (!m_only_reacts && ((!hit.m_whatever && (cannot_be_hurt() || action_has(*entity, "Ignore Impact"))) || is_dead())) return HitResult::kCannotBeHurt;
    const CLifeComponent* const its_life = hit.m_by ? life_of(*hit.m_by) : nullptr;
    if (its_life && its_life->is_dead()) return HitResult::kCannotBeHurt;
    if (hit.m_contact.m_says & Contact::kAt) m_hit_at = hit.m_contact.m_at;

    constexpr float kLittle = 0.1f;
    const bool nothing_new = entity->way(Way::kSamusMovement) && cannot_be_hurt() && canonical(hit.m_damage - kLittle) <= 0 && canonical(hit.m_damage + kLittle) >= 0;
    const bool is_safe_then = !m_only_reacts && !nothing_new;     // for a time

    HitResult result = HitResult::kNothing;
    if (!m_only_reacts) result = lose_to(hit);
    if (result == HitResult::kHurt && hit.m_kinds & kSpikes) crt::random();   // which of two sounds

    const bool reacts = (!hit.m_without_reaction && !(m44 > 0) && !action_has(*entity, "Ignore Reaction") && result != HitResult::kCannotBeHurt) || hit.m_always_reacts;
    const bool climbs = entity->way(Way::kSamusMovement) && action_has(*entity, "Climbing");   // @ 0x005A9AD4
    if (hit.m_by && !climbs && !hit.m_without_turn && !action_has(*entity, "Ignore Rotate To Damage") && (reacts || m_life <= 0)) turn_to(hit, false);

    if (!(m_life > 0)) {
        if (!action_has(*entity, "Ignore Death")) set_state(State::kDead, &hit);
        return result;
    }
    if (reacts) react(hit);
    if (!hit.m_without_reaction && is_safe_then) m_not_hurt_for = m_safe_for;
    return result;
}

Passes CPlayerLifeComponent::lets_through(uint32_t) const { return cannot_be_hurt() ? Passes::kYes : Passes::kNo; }

// The original's takes her colliders out, plays her end and lets the player go back to a save.
void CPlayerLifeComponent::died(State, const Hit*) {
    m_alive_for = m_dead_for = 0;
    log_once("Samus has no energy left, but dying isn't ported yet");
}

}  // namespace msr::game
