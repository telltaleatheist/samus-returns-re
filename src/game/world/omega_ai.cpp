#include "game/world/omega_ai.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <initializer_list>
#include <optional>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/character_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/level_shapes.h"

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
    m_chooses_ahead = m_all_choose = true;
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

Bounds3 CCharClassOmegaAIComponent::fight_box(const CEntity& own) const {
    constexpr float kFalls = 800.0f;
    Bounds3 box = CCharClassBossAIComponent::fight_box(own);
    const auto* const ai = dynamic_cast<const COmegaAIComponent*>(own.way(Way::kAI));
    if (!ai || ai->m_falling.empty()) return box;
    const float y = own.place.place().y;
    box.least.y = std::min(box.least.y, canonical(y - kFalls));
    box.most.y = std::max(box.most.y, canonical(y + kFalls));
    return box;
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

namespace {

// What its plasma has in common: with her within 550 it first leaps back, as far as there is room for, and another way when she has been in a Space Jump's spin for a second.
struct LeapsBack {
    const char* action;
    float behind, spins;
};
void fill_plasma(CCharClassInitSelectorAttack& attack, const char* name, const char* action, std::initializer_list<LeapsBack> leaps) {
    attack.m_name = StringId(name), attack.m_action = StringId(action);
    attack.m_flying = CCharClassAttack::Flying::kNot;
    attack.m_on_screen_for = 0.03f;
    attack.m_least = -1, attack.m_most = 550;
    attack.m_least_distance = attack.m_most_distance = -1;
    for (const LeapsBack& each : leaps) attack.add_choice(StringId(each.action), -1, each.behind, each.spins);
}
CAttackPreset_Default plasma_preset(float chance, float most_pause, float abuse) {
    CAttackPreset_Default its;
    its.set_defaults();
    its.m_least_pause = 0, its.m_most_pause = most_pause, its.m_abuse_time = abuse;
    its.m_near = its.m_medium = its.m_far = its.m_abused_near = its.m_abused_medium = its.m_abused_far = chance;
    return its;
}

}  // namespace

void CCharClassOmegaAIComponent::add_attacks() {
    fill(m_claw, "CLAW", "attackclaw1", 200, -1, 500, preset_of(0.1f, 0));   // 0x003EBCEC
    fill(m_bite, "BITE", "attackbiteinit", 200, 300, 425, preset_of(1, 1));  // 0x003EBB18
    m_bite.m_longer = StringId("attackbiteinitlonger"), m_bite.m_shorter = StringId("attackbiteinitshorter");
    m_bite.m_target_is = CCharClassAttack::kNotCrouched | CCharClassAttack::kNotBall;
    m_bite.m_after_hold = 50;

    fill_plasma(m_stream, "PLASMASTREAM", "attackplasmastreaminit",           // 0x003ED300
                {{"attackplasmastreamabuse3", 1500, 1}, {"attackplasmastreamjumpback3", 1500, -1}, {"attackplasmastreamabuse2", 1125, 1}, {"attackplasmastreamjumpback2", 1125, -1},
                 {"attackplasmastreamabuse1", 750, 1}, {"attackplasmastreamjumpback1", 750, -1}, {"attackcrushingjump", 0, 1}});
    m_stream.m_end = StringId("attackplasmastreamend");
    m_stream.m_after_begin = 3;
    for (int way = 0; way < 2; ++way) m_stream.add_preset(std::make_unique<CAttackPreset_Default>(plasma_preset(0.1f, 0.5f, 1)));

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

    fill_plasma(m_front, "PLASMAFRONT", "attackplasmafront", {{"attackplasmafrontjumpback3", 1500, -1}, {"attackplasmafrontjumpback2", 1125, -1}, {"attackplasmafrontjumpback1", 750, -1}});   // 0x003ECD8C
    m_front.m_target_is = CCharClassAttack::kNotCrouched | CCharClassAttack::kNotBall;
    m_front.m_most_height = 200;
    CAttackPreset_Default fronts = plasma_preset(0.1f, 0.5f, 1);
    fronts.m_player_is = CAttackPreset_Default::kOnFloor;
    for (const char* const each : {"LM_PlasmaArcLeft", "LM_PlasmaArcRight"}) fronts.m_past.append(String(each));
    for (int way = 0; way < 2; ++way) m_front.add_preset(std::make_unique<CAttackPreset_Default>(fronts));

    fill_plasma(m_arc, "PLASMAARC", "attackplasmaarcinit",                    // 0x003EC404
                {{"attackplasmaarcabuse3", 1600, 1}, {"attackplasmaarcjumpback3", 1600, -1}, {"attackplasmaarcabuse2", 1225, 1}, {"attackplasmaarcjumpback2", 1225, -1},
                 {"attackplasmaarcabuse1", 850, 1}, {"attackplasmaarcjumpback1", 850, -1}, {"attackcrushingjump", 0, 1}});
    m_arc.m_down = StringId("attackplasmaarcup2down"), m_arc.m_up = StringId("attackplasmaarcdown2up");
    CAttackPreset_Default none;
    none.set_defaults();
    none.m_enabled = false;                          // only in its second way to fight
    m_arc.add_preset(std::make_unique<CAttackPreset_Default>(none));
    CAttackPreset_Default arcs = plasma_preset(0.1f, 0.5f, 1);
    for (const char* const each : {"LM_PlasmaArcLeft", "LM_PlasmaArcRight"}) arcs.m_past.append(String(each));
    m_arc.add_preset(std::make_unique<CAttackPreset_Default>(arcs));

    const auto fill_for_all = [](CCharClassOmegaStalactiteWaveAttack& attack, float seconds) {   // what the last two have in common
        attack.m_seconds = seconds;
        attack.m_alike = StringId("STALACTITES");
    };
    CAttackPreset_Default whole = plasma_preset(0.1f, 0.5f, 3);
    whole.m_again_after = 30;
    fill_plasma(m_quake, "EARTHQUAKE", "attackearthquakeinit", {{"attackearthquakejumpback3", 1500, -1}, {"attackearthquakejumpback2", 1125, -1}, {"attackearthquakejumpback1", 750, -1}});   // 0x003EC7FC
    fill_for_all(m_quake, 9.5f);
    m_quake.m_most = 500;
    m_quake.m_end = StringId("attackearthquakeend"), m_quake.m_between = 0.25f;
    for (int way = 0; way < 2; ++way) m_quake.add_preset(std::make_unique<CAttackPreset_Default>(whole));

    fill(m_tail, "TAIL", "attacktail1", 200, -1, 550, preset_of(0.1f, 0));   // 0x003EBE30
    m_tail.m_target_is = CCharClassAttack::kNotBall;

    fill_plasma(m_pool, "PLASMAPOOL", "attackplasmapoolspinit", {{"attackplasmapoolspjumpback3", 1500, -1}, {"attackplasmapoolspjumpback2", 1125, -1}, {"attackplasmapoolspjumpback1", 750, -1}});   // in 0x003ECA98
    fill_for_all(m_pool, 9);
    m_pool.m_end = StringId("attackplasmapoolspend");
    m_pool.m_fast = m_pool.m_most = 3300;
    m_pool.add_preset(std::make_unique<CAttackPreset_Default>(none));
    m_pool.add_preset(std::make_unique<CAttackPreset_Default>(whole));
}

void COmegaAIComponent::declare(Declare<COmegaAIComponent>& d) { d.property<&COmegaAIComponent::stalactites, &COmegaAIComponent::set_stalactites>("iNumStalactites", 38); }

void COmegaAIComponent::set_stalactites(int32_t which) {
    if (37 <= which && which <= 40) m_stalactites = which;
}

float COmegaAIComponent::fell_at(int32_t place) const { return 0 <= place && place < m_stalactites ? m_fell_at[place] : -1.0f; }

void COmegaAIComponent::fell(int32_t place, float at) {
    constexpr int32_t kAround = 4;                   // so many before it, and one fewer after it
    if (place < 0 || place >= m_stalactites) return;
    for (int32_t i = std::max(place - kAround, 0); i < std::min(place + kAround, m_stalactites); ++i) m_fell_at[i] = at;
}

// In the order of the original's list, by which they are drawn.
void COmegaAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassOmegaAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_claw, own ? &own->m_claw : nullptr);
    add(m_bite, own ? &own->m_bite : nullptr);
    add(m_stream, own ? &own->m_stream : nullptr);
    add(m_crushing_jump, own ? &own->m_crushing_jump : nullptr);
    add(m_slap, own ? &own->m_slap : nullptr);
    add(m_front, own ? &own->m_front : nullptr);
    add(m_arc, own ? &own->m_arc : nullptr);
    add(m_quake, own ? &own->m_quake : nullptr);
    add(m_tail, own ? &own->m_tail : nullptr);
    add(m_pool, own ? &own->m_pool : nullptr);
}

void COmegaAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const {
    const uint32_t done = asked.m_done ? asked.m_done->size() : 0;
    if (!done || asked.m_done->begin()[done - 1].m_attack != &m_crushing_jump) return CBossAIComponent::order_attacks(asked, preset, by_distance);
    List<CAttack*>& may = asked.m_may;
    std::vector<CAttack*> from_far;
    for (uint32_t i = 0; i < may.size();) {
        CAttack* const each = may.begin()[i];
        if (each != &m_stream && each != &m_front && each != &m_arc && each != &m_quake && each != &m_pool) { ++i; continue; }
        from_far.push_back(each);
        may.remove_at(i);
    }
    if (!from_far.empty()) {
        CBossAIComponent::order_attacks(asked, preset, by_distance);
        if (!may.empty() && may.begin()[0] != &m_crushing_jump) return;
        for (CAttack* const each : from_far) may.append(each);
    }
    CBossAIComponent::order_attacks(asked, preset, by_distance);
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
    if (!arguments) return;                          // FIX (A): the original reads through null without them
    if (kind == 146) return go_on_with_arc(*arguments);
    if (kind != 119) return;
    m_has_shell = false;
    arguments->get(kActive.hash(), &m_has_shell);
    if (m_has_shell) m_shell_life = settings().m_shell_life;
    m_without_shell_for = m_hurt_without_shell = 0;
    m_shell_recovers = false;
}

void COmegaAIComponent::go_on_with_arc(NamedValues& says) {
    static const StringId kAction("Action"), kProbability("Probability"), kFarther("Check Player Min Distance"), kRoom("Check NavPath Min Distance");
    constexpr float kShare = 0x1.0002p-15f;
    const CEntity* const her = target_of(*entity);
    auto* const attacks = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack));
    if (!her || !attacks) return;
    String action;
    float probability = 0, farther = 0, room = 0;
    says.get(kAction.hash(), &action);
    says.get_number(kProbability, &probability), says.get_number(kFarther, &farther), says.get_number(kRoom, &room);
    if (!(canonical(float(crt::random() & 0x7FFF) * kShare) < probability)) return;
    const float at = entity->place.place().x, hers = her->place.place().x;
    if (!is_ahead(*entity, at, hers) || (farther > 0 && !(farther < std::fabs(canonical(hers - at))))) return;
    if (room > 0)
        if (const std::optional<float> end = path_end(!(entity->place.angles().y > 0)); end && std::fabs(canonical(*end - at)) <= room) return;
    attacks->end_attack();
    attacks->begin(-1.0f, &m_arc, kOnlyAfter, StringId(action.c_str()), 0);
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

bool COmegaAIComponent::may_get_angry() const { return !action_has(*entity, "Ignore Attack"); }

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

bool COmegaAIComponent::mark_where_plasma_hits() {
    static const StringId kMark("plasmablasthit"), kEnabled("Enabled"), kActive("Active"), kFront("plasmablast"), kStream("plasmastreamblast"), kShot("DC_Shot"), kStreams("DC_Stream");
    constexpr float kReach = 6000.0f, kHardly = 1e-4f;
    constexpr uint32_t kMeets = 0x401;
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    HeldEffect* const mark = effects ? effects->effect(kMark) : nullptr;
    const ActionCall::Span* const says = action_tag(*entity, "FX Control");
    String shown, born;
    CComponent* const model = entity->way(Way::kModelUpdater);
    const bool fires = model && says && says->arguments && says->arguments->get(kEnabled.hash(), &shown) && says->arguments->get(kActive.hash(), &born);
    const auto both = [&](const StringId& name) { return fires && StringId(shown.c_str()) == name && StringId(born.c_str()) == name; };
    const StringId* const from = both(kFront) ? &kShot : both(kStream) ? &kStreams : nullptr;
    bool hits = false;
    if (from && g_level_shapes) {
        Matrix joint = scale_matrix(1, 1, 1);
        if (DrawnModel* const drawn = model->drawn_model()) drawn->joint_place(*from, joint);
        const auto& rows = joint.rows;
        const Vector3 begin{rows[0][3], rows[1][3], rows[2][3]};
        const Vector3 end{canonical(begin.x + canonical(rows[0][0] * kReach)), canonical(begin.y + canonical(rows[1][0] * kReach)), canonical(begin.z + canonical(rows[2][0] * kReach))};
        const Vector2 a = plane::xy(begin), b = plane::xy(end);
        NearestTouch wall(begin);
        if (hits = g_level_shapes->m_space.test_line(kMeets, Line{a, b, plane::minus(b, a)}, &wall); hits && mark) {
            const float x = canonical(begin.x - end.x), y = canonical(begin.y - end.y), z = canonical(begin.z - end.z);
            const float by = canonical(1.0f / canonical(canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) + kHardly));
            mark->set_place(wall.m_touch.m_contact.m_at);
            mark->set_angles({0, 0, crt::f32_atan2(canonical(y * by), canonical(x * by))});
        }
    }
    if (!mark) return hits;
    const ParticleSystem* const particles = mark->m_object.particles();
    const bool emits = particles && particles->m_emits;
    if (hits && !(emits && mark->m_object.m_on)) effects->enable(kMark, true, false), effects->activate(kMark, true, false);
    if (!hits && emits) effects->activate(kMark, false, true);
    return hits;
}

void COmegaAIComponent::step_light(bool hits) {
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(entity->way(Way::kAIAttack));
    const bool is_lit = hits && attacks && attacks->m_attack == &m_pool && m_path.lines() > 0;   // FIX (A): without a path the original reads before its points
    if (is_lit) {
        const auto* const moves = dynamic_cast<const CCharacterMovement*>(entity->way(Way::kEnemyMovement));
        const float half = moves ? moves->half_side() : 0;
        const Vector2 from = m_path.line(0).from, to = m_path.line(m_path.lines() - 1).to;
        m_light.spread({canonical(from.x - half), from.y, entity->place.place().z}, {canonical(to.x + half), to.y});
    }
    m_light.step(is_lit, m_is_lit && !is_lit, entity->drift_factor);
    m_is_lit = is_lit;
}

void COmegaAIComponent::step(float delta) {
    step_shell(delta);
    step_light(mark_where_plasma_hits());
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
