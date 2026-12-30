#include "game/world/autoad_ai.h"

#include <memory>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/effect_in_pass.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/attack_component.h"
#include "game/world/character_movement.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/fx_component.h"
#include "game/world/player_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassAutoadShockwaveAttack::s_class = a_class<CCharClassAutoadShockwaveAttack, CCharClassAttack>("CCharClassAutoadShockwaveAttack");
constinit CClass CAutoadShockwaveAttack::s_class = a_class<CAutoadShockwaveAttack, CAttack>("CAutoadShockwaveAttack");
constinit CClass CCharClassAutoadAIComponent::s_class = a_class<CCharClassAutoadAIComponent, CCharClassRobotAIComponent>("CCharClassAutoadAIComponent");
constinit CClass CAutoadAIComponent::s_class = a_class<CAutoadAIComponent, CRobotAIComponent>("CAutoadAIComponent");
constinit CClass CCharClassAutoadBlackAIComponent::s_class = a_class<CCharClassAutoadBlackAIComponent, CCharClassAutoadAIComponent>("CCharClassAutoadBlackAIComponent");
constinit CClass CAutoadBlackAIComponent::s_class = a_class<CAutoadBlackAIComponent, CAutoadAIComponent>("CAutoadBlackAIComponent");

namespace {
constexpr const char* kAngry = "angry";              // an action, and an effect
}

void CCharClassAutoadAIComponent::declare(Declare<CCharClassAutoadAIComponent>& d) {
    using C = CCharClassAutoadAIComponent;
    d.field<&C::m_detection_radius>("m_fDetectionRadius", 300.0f);
    d.field<&C::m_damage_radius>("m_fDamageRadius", 500.0f);
    d.field<&C::m_expands_for>("m_fExpansionTime", 1.0f);
    d.field<&C::m_stays_for>("m_fTimeAtMaxRadius", 0.1f);
    d.field<&C::m_reaction_radius>("m_fReactionRadius", 200.0f);
    d.field<&C::m_damage>("m_sShockwaveAttackDamageName", "");
    d.field<&C::m_aeion>("m_sShockwaveAttackSEDamageName", "");
    d.field<&C::m_disables>("m_sShockwaveAttackDisableAbilitiesName", "");
}

float CCharClassAutoadShockwaveAttack::damage() const { return attack_damage(m_damage.c_str()); }
float CCharClassAutoadShockwaveAttack::aeion() const { return attack_damage(m_aeion.c_str()); }
float CCharClassAutoadShockwaveAttack::disables_for() const { return attack_damage(m_disables.c_str()); }

void CCharClassAutoadAIComponent::set_defaults() {
    CCharClassRobotAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;                   // and +0x5C, which nothing found reads
}

void CCharClassAutoadAIComponent::add_attacks() {
    m_shockwave.m_name = StringId("SHOCKWAVE");
    m_shockwave.m_action = StringId("attackshockwave");
    m_shockwave.m_flying = CCharClassAttack::Flying::kNot;
    m_shockwave.m_after_begin = 0.33f;
    m_shockwave.m_sight = Sight::kPosition;
    m_shockwave.m_on_screen = true;
    m_shockwave.m_on_screen_for = 0;
    m_shockwave.m_after_pause = true;
    m_shockwave.m_reaches_target = false;
    m_shockwave.m_most_distance = m_detection_radius;
    m_shockwave.m_radius = m_damage_radius;
    m_shockwave.m_reaction_radius = m_reaction_radius;
    m_shockwave.m_expands_for = m_expands_for;
    m_shockwave.m_stays_for = m_stays_for;
    m_shockwave.m_damage = m_damage;
    m_shockwave.m_aeion = m_aeion;
    m_shockwave.m_disables = m_disables;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = preset->m_most_pause = 3.0f;
    preset->m_looks_to_target = false;
    m_shockwave.add_preset(std::move(preset));
}

void CAutoadShockwaveAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_own = dynamic_cast<const CCharClassAutoadShockwaveAttack*>(its);
}

bool CAutoadShockwaveAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (plays_action(*m_entity, kAngry) || !CAttack::may_be_chosen(asked, number)) return false;
    const auto* const ai = dynamic_cast<const CAutoadAIComponent*>(m_entity->way(Way::kAI));
    return ai && ai->m1A4 <= 0;                      // @ 0x005A1ADC
}

ShockWave CAutoadShockwaveAttack::wave() const {
    ShockWave wave;
    wave.m_actor = StringId("shockwave");
    wave.m_at = m_entity->place.place();
    wave.m_most = m_its_own->m_radius;
    wave.m_seconds = m_its_own->m_expands_for;
    wave.m_stays = m_its_own->m_stays_for;
    wave.m_side = uint32_t(Side::kPlayers);
    wave.m_aeion = m_its_own->aeion();
    wave.m_hit.m_damage = m_its_own->damage();
    wave.m_disables_for = m_its_own->disables_for();
    return wave;
}

void CAutoadShockwaveAttack::event_148() { send_shock_wave(wave(), *m_entity); }

void CAutoadAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CRobotAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_shockwave);
    const auto* const own = dynamic_cast<const CCharClassAutoadAIComponent*>(its);
    m_shockwave.take_settings(own ? &own->m_shockwave : nullptr);
}

HeldEffect* CAutoadAIComponent::anger() const {
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    HeldEffect* const its = effects ? effects->effect(StringId(kAngry)) : nullptr;
    return its && its->m_object.particles() ? its : nullptr;   // @ 0x005A4228
}

void CAutoadAIComponent::keep_last_reached(const Vector3& place) {
    static const StringId kPlace("v3LastReachablePos");
    m_last_reached = place;
    m_values.set(section(), kPlace, place);
}

void CAutoadAIComponent::set_detected(bool yes) {
    if (m_detected != yes && !plays_action(*entity, kAngry)) take_detected(yes);
}

void CAutoadAIComponent::take_detected(bool yes) {
    static const StringId kDetected("bDetected");
    m_detected = yes;
    m_values.set(section(), kDetected, yes);
    if (auto* const moves = dynamic_cast<CSideEnemyMovement*>(entity->way(Way::kMovement))) moves->side_walk = StringId(yes ? "run" : "walk");
    if (yes) {
        start_action(*entity, kAngry);
        m_unseen_for = 0;
    } else if (HeldEffect* const its = anger()) {
        its->m_object.particles()->set_emits(false);
    }
}

void CAutoadAIComponent::begin_anew() {
    keep_last_reached(entity->place.place());
    take_detected(false);
}

void CAutoadAIComponent::begin_play() {
    begin_anew();
    if (HeldEffect* const its = anger()) its->m_object.set_can_be_unseen(false);
}

void CAutoadAIComponent::put_away() { begin_anew(); }

void CAutoadAIComponent::step(float delta) {
    CRobotAIComponent::step(delta);
    m_unseen_for = sees(Sight::kPosition) ? 0.0f : canonical(m_unseen_for + delta);
}

bool CAutoadAIComponent::sees(Sight how, const SightLine& line) const {
    const CEntity* const target = target_of(*entity);
    if (!target || target == game_entities().m_second_player.get()) return CAIComponent::sees(how, line);   // FIX (A): without a target the original reads through null
    const auto* const moves = dynamic_cast<const CPlayerMovement*>(target->way(Way::kMovement));
    Collider* const body = moves ? moves->m_hittable : nullptr;   // FIX (A): the same without a movement of a player's
    if (!body) return false;
    if (body->m_bounds_are_old) body->find_bounds();
    const float feet = target->place.place().y, low = body->m_bounds.least.y, high = body->m_bounds.most.y;
    const auto* const own = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kMovement));
    const float half = own ? own->half_side() : 0.0f;
    const auto sees_at = [&](float up) { return CAIComponent::sees(how, {3, line.m_from, {canonical(0.0f + line.m_to.x), canonical(up + line.m_to.y)}}); };
    return sees_at(canonical(canonical(canonical(low + high) * 0.5f) - feet)) || sees_at(canonical(canonical(high - half) - feet)) || sees_at(canonical(canonical(low + half) - feet));
}

void CAutoadAIComponent::on_ground_again() { start_action(*entity, "relax", kOnlyAfter); }

void CAutoadAIComponent::look_for_target(bool* reached, bool* there, int32_t*) {
    const CEntity* const target = target_of(*entity);
    *reached = *there = target != nullptr;
    if (!target || m_path.lines() == 0) return;
    const auto* const its = dynamic_cast<const CCharClassAutoadAIComponent*>(m_own);
    const Vector2 at = plane::xy(target->place.place());
    float nearest = 0x1.fffffep127f;
    Vector2 on_path{0, 0};
    for (uint32_t i = 0; i < m_path.lines(); ++i) {
        Vector2 here{0, 0};
        const float far = m_path.distance(i, at, &here);
        if (far < nearest) nearest = far, on_path = here;
    }
    *reached = *there = its && crt::le_or_nan(nearest, its->m_detection_radius);
    if (*reached) keep_last_reached({on_path.x, on_path.y, 0});
}

HitResult CAutoadBlackAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    return HitResult::kNothing;
}

}  // namespace msr::game
