#include "game/world/life_component.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/audio_component.h"
#include "game/world/energy_shield.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/movement.h"
#include "game/world/script_component.h"
#include "game/world/spawn_point.h"
#include "game/world/zeta_fire.h"

namespace msr::game {

using crt::canonical;

constinit CClass CLifeComponent::s_class = an_abstract_class<CLifeComponent, CComponent>("CLifeComponent");
constinit CClass CCharacterLifeComponent::s_class = an_abstract_class<CCharacterLifeComponent, CLifeComponent>("CCharacterLifeComponent");

namespace {
constexpr int32_t kLeast = 0x34000000;               // compared as whole numbers: 2 to the -23rd
}

// @ 0x002C1418
void CLifeComponent::declare(Declare<CLifeComponent>& d) {
    using C = CLifeComponent;
    d.field<&C::m_leaves_space>("m_bDisableCollidersOnDead", true);
    d.field<&C::m85>("m_bWantsCameraFXPreset", true);
    d.function<&C::set_on_damage_callback>("SetOnDamageCallback");
    d.property<&C::most, &C::set_most>("m_fMaxLife", -1.0f);
    d.property<&C::life, &C::set_life_told>("m_fCurrentLife", -1.0f);
    d.property<&C::m_keeps_last>("m_bCurrentLifeLocked", false);
    d.function<&C::set_only_reacts>("SetInvulnerableWithReaction");
    d.function<&C::set_cannot_be_hurt>("SetInvulnerable");
    d.function<&C::set_not_hurt_for>("SetInvulnerableFor");
}

// Of a creature whose AI has its settings the file's number doesn't count.
void CLifeComponent::set_params(MemoryStream& given) {
    CComponent::set_params(given);
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!ai || !ai->m_own) {
        float most = -1.0f;
        given.read(&most, sizeof most);
        set_most(most);
    }
    set_life(m_most, true);
    m_state = State::kAlive;
    m_alive_for = m_dead_for = 0;
}

void CLifeComponent::renew() {
    CComponent::renew();
    m_state = State::kAlive;
    m_alive_for = m_dead_for = 0;
    m_cannot_be_hurt = false;
    m_not_hurt_for = 0;
    m_only_reacts = false;
    m_hurt_at = 0;
    mB0 = false;
}

void CLifeComponent::level_changed() {
    m_cannot_be_hurt = false;
    m_not_hurt_for = 0;
    m_only_reacts = false;
    if (CComponent* const its = entity->way(Way::kCollision)) its->turned_on();
}

void CLifeComponent::step(float delta) {
    CComponent::step(delta);
    for (float* const left : {&m3C, &m44, &m_not_hurt_for})
        if (*left > 0) {
            *left = canonical(*left - delta);
            if (!(*left > 0)) *left = 0;
        }
    m_alive_for = m_state == State::kAlive ? canonical(m_alive_for + delta) : 0.0f;
    m_dead_for = is_dead() ? canonical(m_dead_for + delta) : 0.0f;
}

int32_t CLifeComponent::call(FunctionCall& given) {
    static const StringId kMost("MaxLife"), kDead("IsDead"), kLife("CurrentLife"), kShare("CurrentLifePct"), kShift("SetDamageFXOffset"), kJoint("SetDefaultImpactNode"),
        kFromItems("InitFromInventory");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    const auto answer = [&values](float number) {
        const float its = crt::to_f32(crt::to_f64(number));   // as it goes through a double: a denormal is 0
        return static_cast<int32_t>(values.write(&its, sizeof its) != 0);
    };
    if (!given.m30) {
        if (name == kMost) return answer(m_most);
        if (name == kDead) {
            const uint8_t dead = is_dead();
            return values.write(&dead, sizeof dead) != 0;
        }
        if (name == kLife) return answer(m_life);
        if (name == kShare) return answer(std::bit_cast<int32_t>(m_most) > kLeast ? canonical(m_life / m_most) : 0.0f);
    } else if (name == kShift) {
        values.move_to(0);
        uint32_t count = 0;
        for (float* const part : {&m_hit_shift.x, &m_hit_shift.y, &m_hit_shift.z}) count += values.read(part, sizeof *part);
        return count != 0;
    }
    if (name == kJoint) {
        char joint[MemoryStream::kText + 1];
        values.move_to(0);
        values.read_text(joint);
        m_hit_joint.set(joint);
        return 1;
    }
    if (name == kFromItems) {
        take_from_items();
        return 1;
    }
    return CComponent::call(given);
}

void CLifeComponent::happened(int16_t kind, NamedValues* arguments) {
    static const uint32_t kAction = name_hash("Launch Dead Animation"), kPlayer = name_hash("Set Player As Instigator");
    if (kind != 35) return;
    bool with_action = true, by_player = false;
    if (arguments) arguments->get(kAction, &with_action), arguments->get(kPlayer, &by_player);
    die(with_action, by_player);
}

void CLifeComponent::set_life(float life, bool) {
    if (life <= 0) life = 0;
    else if (life >= m_most) life = m_most;
    m_life = life;
    if (is_dead() && life > 0) set_state(State::kAlive, nullptr);
}

void CLifeComponent::set_most(float most) {
    m_most = most;
    set_life(m_life < most ? m_life : most, true);
}

void CLifeComponent::die(bool with_action, bool by_player) {
    if (is_dead()) return;
    set_life(0, true);
    Hit hit;
    hit.m_without_action = !with_action;
    if (by_player) hit.m_by = game_entities().m_player.get();
    set_state(State::kDead, &hit);
}

Passes CLifeComponent::lets_through(uint32_t kinds, const Collider*) const {
    if (kinds & (kWaveBeam | kSpazerBeam | kPlasmaBeam)) return Passes::kYes;
    // Of all shots only those of the Beam Burst meet a Zeta's fire.
    return !(kinds & kWeaponBoost) && dynamic_cast<const CZetaFireBallMovement*>(entity->way(Way::kMovement)) ? Passes::kYes : Passes::kNo;
}

HitResult CLifeComponent::lose_to(const Hit& hit) {
    const float before = m_life;
    const bool nothing_counts = m3C > 0 || action_has(*entity, "Ignore Damage");
    const float damage = nothing_counts ? 0.0f : hit.m_damage;
    HitResult result = nothing_counts ? HitResult::kCannotBeHurt : HitResult::kNothing;
    if (damage > 0 && m_life > 0) set_life(canonical(m_life - damage), true);
    if (before > m_life || (action_has(*entity, "Ignore Death") && before <= 0 && damage > 0)) result = HitResult::kHurt;
    if (armor_gives_back(*entity, hit)) set_life(before, true);
    if (m_keeps_last && m_life <= 0) m_life = 1.0f;
    if (before > 0 && m_life <= 0) lost_all(before, hit);
    return result;
}

// Fire that goes on hurting Samus is told of once a second.
void CLifeComponent::tell_hurt(const Hit& hit, bool to_script) {
    static const StringId kFirst("levels/spikes_pain_01.wav"), kSecond("levels/spikes_pain_02.wav");
    CScriptComponent* const script = to_script ? script_of(*entity) : nullptr;
    if (script && *m_when_hurt.c_str()) script->call_own(m_when_hurt.c_str(), {hit.m_by ? hit.m_by->name.c_str() : "", hit.m_damage});
    if (hit.m_effect == HitEffect::kFire && game_entities().m_player.get() == entity) {
        if (std::bit_cast<int32_t>(canonical(g_game->m_game_time - m_hurt_at)) < std::bit_cast<int32_t>(1.0f)) return;
        m_hurt_at = g_game->m_game_time;
    }
    if (hit.m_kinds & kSpikes) sound_of(*entity, any_of({&kFirst, &kSecond}), {.volume = 1, .near = 200, .far = 1500, .pitch = 1});
}

void CLifeComponent::tell_point() {
    if (CSpawnPointComponent* const point = point_of(*entity)) point->died(*entity);   // @ 0x002C1148
    mB0 = true;
}

void CLifeComponent::died(State, const Hit* hit) {
    m_alive_for = m_dead_for = 0;
    const auto* const ai = dynamic_cast<const CAIComponent*>(entity->way(Way::kAI));
    if (!ai || ai->m_tells_point) tell_point();
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnDead", {hit && hit->m_by ? hit->m_by->name.c_str() : ""});
    CComponent* const colliders = entity->way(Way::kCollision);
    if (m_leaves_space && colliders) colliders->turned_off();
}

void CLifeComponent::came_alive(State) { m_alive_for = m_dead_for = 0; }

void CLifeComponent::set_state(State to, const Hit* hit) {
    const State before = m_state;
    if (before == to) return;
    m_state = to;
    if (to == State::kAlive) came_alive(before);
    else if (to == State::kDead) died(before, hit);
}

bool CLifeComponent::gain_part(float part) {
    const float more = canonical(m_most * part);
    if (!(more > 0) || !(m_life < m_most)) return false;
    set_life(canonical(m_life + more), true);
    return true;
}

bool CLifeComponent::lose(float life) {
    if (!(life > 0) || !(m_life > 0)) return false;
    set_life(canonical(m_life - life), true);
    return true;
}

bool CLifeComponent::lose_part(float part) { return lose(canonical(m_most * part)); }

void CLifeComponent::take_from_items() {
    static const StringId kMost("ITEM_MAX_LIFE"), kLife("ITEM_CURRENT_LIFE");
    const auto* const items = static_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    if (!items) return set_life(m_most, true);
    const float most = items->amount(kMost);
    const float life = items->knows(kLife) ? items->amount(kLife) : most;
    set_most(most);
    set_life(life, false);
}

// @ 0x003B6854
void CCharacterLifeComponent::declare(Declare<CCharacterLifeComponent>& d) {
    d.field<&CCharacterLifeComponent::m_hurt_action>("m_sImpactAnim", "");
    d.field<&CCharacterLifeComponent::m_death_action>("m_sDeadAnim", "");
}

void CCharacterLifeComponent::step(float delta) {
    CLifeComponent::step(delta);
    if (is_dead() || std::bit_cast<int32_t>(m_life) >= kLeast || action_has(*entity, "Ignore Death")) return;
    const Hit hit;
    set_state(State::kDead, &hit);
}

Passes CCharacterLifeComponent::lets_through(uint32_t kinds, const Collider*) const { return kinds & kPlasmaBeam ? Passes::kYes : Passes::kNo; }

CLifeComponent* life_of(const CEntity& entity) { return static_cast<CLifeComponent*>(entity.way(Way::kLife)); }

Vector3 CCharacterLifeComponent::away_angles(const Hit& hit) const {
    if (!hit.m_by) return entity->place.angles();
    if (hit.m_turns_to) return *hit.m_turns_to;
    float x = hit.m_by->place.place().x;
    if (hit.m_turns_to_collider && hit.m_by_collider) {
        if (hit.m_by_collider->m_bounds_are_old) hit.m_by_collider->find_bounds();
        x = canonical(canonical(hit.m_by_collider->m_bounds.least.x + hit.m_by_collider->m_bounds.most.x) * 0.5f);
    }
    constexpr float kSide = 0x1.921fb6p+0f;
    return {0, x > entity->place.place().x ? kSide : -kSide, 0};
}

void CCharacterLifeComponent::turn_to(Hit& hit, bool always) {
    const auto* const moves = static_cast<CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves || !hit.m_by || (!always && moves->keeps_its_angles())) return;
    entity->face(away_angles(hit));
    hit.m_turned = true;
}

}  // namespace msr::game
