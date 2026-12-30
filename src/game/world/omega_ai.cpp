#include "game/world/omega_ai.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassOmegaAIComponent::s_class = a_class<CCharClassOmegaAIComponent, CCharClassBossAIComponent>("CCharClassOmegaAIComponent");
constinit CClass COmegaAIComponent::s_class = a_class<COmegaAIComponent, CBossAIComponent>("COmegaAIComponent");
constinit CClass COmegaAttackComponent::s_class = a_class<COmegaAttackComponent, CAIAttackComponent>("COmegaAttackComponent");

namespace {

const StringId kRibs("ribsdamage");

struct Part { bool chest, mouth, neck; };
Part part_of(const StringId& kind) {
    static const StringId kChest("chest"), kChestHeld("chestgrab"), kMouth("mouth"), kNeck("neck");
    return {kind == kChest || kind == kChestHeld, kind == kMouth, kind == kNeck};
}

// What a hit's harm to its shell is multiplied by: always by the ordinary Omega's numbers, for the evolved one too. In 0x0031879C
float shell_factor(uint32_t kinds) {
    using F = OmegaFactors;
    const F& all = CTunableCharClassOmegaAIComponent::s_tunable;
    if (kinds & kWeaponBoost) {
        const bool usual = g_time_speed == 1.0f;
        if (kinds & kPlasmaBeam) return usual ? all.shell_plasma_beam_boost : all.shell_plasma_beam_boost_phase;
        if (kinds & kSpazerBeam) return usual ? all.shell_spazer_beam_boost : all.shell_spazer_beam_boost_phase;
        if (kinds & kWaveBeam) return usual ? all.shell_wave_beam_boost : all.shell_wave_beam_boost_phase;
        return 1.0f;
    }
    if (kinds & kChargeBeam) return kinds & kPlasmaBeam ? all.shell_plasma_beam_charge : kinds & kSpazerBeam ? all.shell_spazer_beam_charge : kinds & kWaveBeam ? all.shell_wave_beam_charge : kinds & kIceBeam ? all.shell_ice_beam_charge : 1.0f;
    if (kinds & kPlasmaBeam) return all.shell_plasma_beam;
    if (kinds & kSpazerBeam) return all.shell_spazer_beam;
    if (kinds & kWaveBeam) return all.shell_wave_beam;
    return kinds & kIceBeam ? all.shell_ice_beam : kinds & kMissile ? all.shell_missile : kinds & kSuperMissile ? all.shell_super_missile : 1.0f;
}

}  // namespace

void CCharClassOmegaAIComponent::declare(Declare<CCharClassOmegaAIComponent>& d) {
    using C = CCharClassOmegaAIComponent;
    d.property<&C::m_shell_recovers_after>("m_fTimeToRecoverDermoskeleton", 30.0f);
    d.property<&C::m_shell_recovers_at>("m_fDamageToRecoverDermoskeleton", 1000.0f);
    d.property<&C::m_shell_life>("m_fDermoskeletonLife", 7000.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/omega/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/omega/cameras/deathclose.bccam");
    d.field<&C::m_stalactite>("m_sStalactiteCharClassName", "omegastalactite");
    d.field<&C::m_is_evolved>("m_bEvolved", false);
}

void CCharClassOmegaAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassOmegaAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = m_camera_from, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

StringId CCharClassOmegaAIComponent::turn_action(const CEntity& own) const {
    static const StringId kArc("PLASMAARC");
    constexpr float kNear = 400;
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    if (!ai) return StringId("turn180");
    if (!ai->m_done.empty()) {
        const AttackDone& last = ai->m_done.begin()[ai->m_done.size() - 1];
        if (last.m_attack->m_its && last.m_attack->m_its->m_name == kArc && plane::whole(canonical(game_entities().game_time() - last.m_at)) < plane::whole(1.0f)) return StringId("turn180");
    }
    const CEntity* const her = target_of(own);
    if (!her) return StringId("attackturn180");
    const Vector3 at = own.place.place(), hers = her->place.place();
    const float x = canonical(hers.x - at.x), y = canonical(hers.y - at.y), z = canonical(hers.z - at.z);
    const float far = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
    return StringId(plane::whole(far) < plane::whole(kNear) ? "attackturn180" : "turn180");
}

bool CCharClassOmegaAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    if (hit.m_kinds & (kEnergyShield | kScrewAttack)) return true;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    if (hit.m_kinds & kSpinAttack || !hit.m_touched || !colliders) return false;
    const Part part = part_of(colliders->kind_of(*hit.m_touched));
    if (!part.chest && !part.mouth && !part.neck) return true;
    const auto* const ai = dynamic_cast<const COmegaAIComponent*>(own.way(Way::kAI));
    return ai && !ai->m_has_shell && !(hit.m_kinds & (kIceBeam | kMissile | kSuperMissile | kWeaponBoost));
}

ElectrifiedReaction CCharClassOmegaAIComponent::reaction_to_armor(const Hit& hit) const {
    static const StringId kPool("fDamageOmegaPlasmaPool"), kPoolEvolved("fDamageOmegaEvolvedPlasmaPool"), kStream("plasmastream"), kPlasma("plasma");
    const bool is_pool = hit.m_damage_name == kPool || hit.m_damage_name == kPoolEvolved;
    return is_pool || (hit.m_by_collider && (hit.m_by_collider->m_name == kStream || hit.m_by_collider->m_name == kPlasma)) ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

namespace {

// What all have in common that it does from near by: it stands, was on the screen for a moment, and she isn't higher above it than that.
CAttackPreset_Default preset_of(float near, float far) {
    CAttackPreset_Default its;
    its.set_defaults();
    its.m_least_pause = 0, its.m_most_pause = 0.5f, its.m_abuse_time = 3.0f;
    its.m_player_is = CAttackPreset_Default::kOnFloor;
    its.m_at_end_less_than = 2.0f;
    its.m_near = its.m_medium = its.m_abused_near = its.m_abused_medium = near;
    its.m_far = its.m_abused_far = far;
    return its;
}

void fill(CCharClassAttack& attack, const char* name, const char* action, float most_height, float least, float most, const CAttackPreset_Default& preset) {
    attack.m_name = StringId(name), attack.m_action = StringId(action);
    attack.m_flying = CCharClassAttack::Flying::kNot;
    attack.m_on_screen_for = 0.03f;
    attack.m_most_height = most_height, attack.m_least_distance = least, attack.m_most_distance = most;
    for (int way = 0; way < 2; ++way) attack.add_preset(std::make_unique<CAttackPreset_Default>(preset));
}

}  // namespace

void CCharClassOmegaAIComponent::add_attacks() {
    fill(m_claw, "CLAW", "attackclaw1", 200, -1, 500, preset_of(0.1f, 0));   // 0x003EBCEC
    fill(m_bite, "BITE", "attackbiteinit", 200, 300, 425, preset_of(1, 1));  // 0x003EBB18
    m_bite.m_longer = StringId("attackbiteinitlonger"), m_bite.m_shorter = StringId("attackbiteinitshorter");
    m_bite.m_target_is = CCharClassAttack::kNotCrouched | CCharClassAttack::kNotBall;
    m_bite.m_after_hold = 50;

    CAttackPreset_Default leaps;                     // 0x003ED074
    leaps.set_defaults();
    leaps.m_least_pause = 0, leaps.m_most_pause = 0.5f, leaps.m_abuse_time = 0.5f;
    leaps.m_minds_distance = true;
    leaps.m_medium = leaps.m_far = leaps.m_abused_medium = leaps.m_abused_far = 0.1f;
    fill(m_crushing_jump, "CRUSHINGJUMP", "attackcrushingjump", 600, 550, 1650, leaps);
    m_crushing_jump.m_after_begin = 3;

    CAttackPreset_Default slaps = preset_of(0.1f, 0);   // 0x003EBFA4
    slaps.m_abuse_time = 5;
    slaps.m_short_of.append(String("LM_SlapLeft")), slaps.m_short_of.append(String("LM_SlapRight"));
    fill(m_slap, "SLAP", "attackslap", 200, -1, 450, slaps);

    fill(m_tail, "TAIL", "attacktail1", 200, -1, 550, preset_of(0.1f, 0));   // 0x003EBE30
    m_tail.m_target_is = CCharClassAttack::kNotBall;
}

void COmegaAIComponent::declare(Declare<COmegaAIComponent>& d) { d.property<&COmegaAIComponent::stalactites, &COmegaAIComponent::set_stalactites>("iNumStalactites", 38); }

void COmegaAIComponent::set_stalactites(int32_t which) {
    if (37 <= which && which <= 40) m_stalactites = which;
}

// In the order of the original's list, by which they are drawn.
void COmegaAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassOmegaAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_claw, own ? &own->m_claw : nullptr);
    add(m_bite, own ? &own->m_bite : nullptr);
    add(m_crushing_jump, own ? &own->m_crushing_jump : nullptr);
    add(m_slap, own ? &own->m_slap : nullptr);
    add(m_tail, own ? &own->m_tail : nullptr);
}

void COmegaAIComponent::attack_begun(const CAttack& attack) {
    CBossAIComponent::attack_begun(attack);
    if (&attack != &m_bite) return;
    const CAnimationComponent* const animation = animation_of(*entity);
    if (!animation) return;
    const Action* const plays = animation->action_in("FullBody");
    m_last_bite = StringId(plays ? plays->name.c_str() : "");
}

void COmegaAIComponent::renew() {
    CBossAIComponent::renew();
    m_last_bite = StringId("");
    m_used_tail = false;
    m_has_shell = true;
    m_shell_life = settings().m_shell_life;
    m_shell_is_to_break = false;
    m_without_shell_for = m_hurt_without_shell = 0;
    m_shell_recovers = false;
    m_shell_recovered = 0;
    m_stalactites = 39;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->enable(kRibs, false, false);
}

void COmegaAIComponent::begin_play() {
    CBossAIComponent::begin_play();
    m_shell_life = settings().m_shell_life;
}

void COmegaAIComponent::happened(int16_t kind, NamedValues* arguments) {
    static const StringId kActive("Active");
    CBossAIComponent::happened(kind, arguments);
    if (kind != 119 || !arguments) return;           // FIX (A): the original reads through null without them
    m_has_shell = false;
    arguments->get(kActive.hash(), &m_has_shell);
    if (m_has_shell) m_shell_life = settings().m_shell_life;
    m_without_shell_for = m_hurt_without_shell = 0;
    m_shell_recovers = false;
}

void COmegaAIComponent::was_hurt(const Hit& hit) {
    CBossAIComponent::was_hurt(hit);
    if (!m_has_shell) m_hurt_without_shell = canonical(m_hurt_without_shell + hit.m_damage);
}

void COmegaAIComponent::break_shell() {
    m_shell_is_to_break = action_has(*entity, "Omega Cant Break Dermoskeleton");
    if (!m_shell_is_to_break) start_action(*entity, "breakcore", kOnlyAfter);
}

void COmegaAIComponent::harm_shell(float by) {
    constexpr float kFlash = 0.1f;
    m_shell_life = canonical(m_shell_life - by);
    if (m_shell_life <= 0) break_shell();
    m_shell_flashes_for = kFlash;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;
    const HeldEffect* const ribs = effects->effect(kRibs);
    effects->enable(kRibs, true, ribs && !ribs->m_object.m_on);
}

HitResult COmegaAIComponent::met_hit(Hit& hit) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    if (action_has(*entity, "Omega Ignore Impacts")) return HitResult::kNoHarm;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const bool is_touched = hit.m_touched && colliders;
    const Part part = is_touched ? part_of(colliders->kind_of(*hit.m_touched)) : Part{};
    if (is_touched) {
        const CGrabComponent* const holds = grab_of(*entity);
        const bool is_held = holds && holds->is_in_grab();
        const MetroidFactors& all = settings().m_is_evolved ? static_cast<const MetroidFactors&>(CTunableCharClassOmegaEvolvedAIComponent::s_tunable) : CTunableCharClassOmegaAIComponent::s_tunable;
        if (is_held || part.mouth || (part.chest && !m_has_shell)) hit.m_damage = canonical(hit.m_damage * metroid_factor(all, hit.m_kinds, is_held ? MetroidPart::kHeld : part.mouth ? MetroidPart::kMouth : MetroidPart::kCore));
    }
    if (const HitResult answer = CBossAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (!is_touched) return HitResult::kNothing;
    if (hit.m_kinds & kSpinAttack) {
        if (!(hit.m_kinds & kIceBeam) || !part.chest) return HitResult::kHurt;
        if (!m_has_shell) return HitResult::kNothing;
        harm_shell(hit.m_damage);
        return HitResult::kHurt;
    }
    if (part.mouth || part.neck) {
        if (!(hit.m_kinds & (kIceBeam | kMissile | kSuperMissile | kWeaponBoost))) return HitResult::kNoHarm;
        const bool staggers = hit.m_kinds & kSuperMissile && action_has(*entity, "Can Be Staggered");
        if (staggers) start_action(*entity, "stagger");
        if (part.mouth && (!entity->way(Way::kAnimation) || action_has(*entity, "Omega Mouth Opened"))) return HitResult::kNothing;
        return staggers ? HitResult::kHurt : HitResult::kNoHarm;
    }
    if (hit.m_kinds & (kBomb | kGrappleBeam)) return HitResult::kCannotBeHurt;
    if (!m_has_shell) return HitResult::kNothing;
    if (hit.m_kinds & kPowerBomb) m_shell_life = 0;
    harm_shell(hit.m_kinds & kPowerBomb ? 0.0f : canonical(shell_factor(hit.m_kinds) * hit.m_damage));
    return HitResult::kHurt;
}

bool COmegaAIComponent::may_be_held_by(const Hit& hit) const {
    static const StringId kChest("chest");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    return !m_has_shell && hit.m_touched && colliders && colliders->kind_of(*hit.m_touched) == kChest;
}

void COmegaAIComponent::step_shell(float delta) {
    if (m_shell_is_to_break && m_has_shell) break_shell();
    if (m_shell_recovered != 0) return;
    if (m_has_shell) {
        if (m_shell_life <= 0) break_shell();
        return;
    }
    m_without_shell_for = canonical(m_without_shell_for + delta);
    if (m_shell_recovers || !(settings().m_shell_recovers_after <= m_without_shell_for || settings().m_shell_recovers_at <= m_hurt_without_shell)) return;
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Ignore Attack") || action_has(*entity, "Attack") || !start_action(*entity, "recovercore")) return;
    m_shell_recovers = true;
    ++m_shell_recovered;
}

uint32_t COmegaAIComponent::her_ways() const {
    constexpr float kNear = 300;
    const CEntity* const her = target_of(*entity);
    if (!her || !(plane::whole(std::fabs(canonical(her->place.place().x - entity->place.place().x))) < plane::whole(kNear))) return 0;
    return spins_for_long(*her) ? kSpaceJumps : clings_above(*her) ? kSpiderBall : 0;
}

// She keeps out of its reach before it and it has turned round twice for her; or she is a ball right under it and it did three times.
bool COmegaAIComponent::is_abused() const {
    constexpr float kUnder = 200;
    const CEntity& her = *target_of(*entity);
    const Vector3 at = entity->place.place(), hers = her.place.place();
    if (m810 >= 2 && her_ways()) {
        const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
        if (moves && canonical(moves->look.x * canonical(hers.x - at.x)) > 0) return true;   // FIX (A): the original reads through null without one
    }
    const CLifeComponent* const life = life_of(her);
    return m810 >= 3 && her.way(Way::kMorphBallMovement) && at.y > hers.y && life && !life->cannot_be_hurt() && plane::whole(std::fabs(canonical(hers.x - at.x))) < plane::whole(kUnder);
}

// It jumps back from her then, unless there is more room before it than behind it.
void COmegaAIComponent::step_abuse() {
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!target_of(*entity) || !entity->way(Way::kAnimation) || action_has(*entity, "Ignore Attack") || action_has(*entity, "Turn") || !attacks || attacks->m_attacks || !is_abused()) return;
    const std::optional<float> left = path_end(true), right = path_end(false);
    if (!left || !right) return;
    const float at = entity->place.place().x;
    float ahead = canonical(*right - at), behind = canonical(at - *left);
    if (entity->place.angles().y <= 0) std::swap(ahead, behind);
    if (ahead <= behind && start_action(*entity, "abusejumpback")) m810 = 0;
}

void COmegaAIComponent::step(float delta) {
    step_shell(delta);
    step_abuse();
    if (m_shell_flashes_for > 0) {
        m_shell_flashes_for = canonical(m_shell_flashes_for - delta);
        auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
        if (m_shell_flashes_for <= 0 && effects) effects->enable(kRibs, false, false);
    }
    CBossAIComponent::step(delta);
}

HitResult COmegaAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    static const StringId kPlasma("plasma"), kStream("plasmastream");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (colliders && hit.m_by_collider)
        if (const StringId& kind = colliders->kind_of(*hit.m_by_collider); kind == kPlasma || kind == kStream) hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
