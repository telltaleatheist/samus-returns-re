#include "game/world/energy_shield.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <variant>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/placement.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/ability_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fleech_swarm.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_model.h"
#include "game/world/script_component.h"
#include "game/world/special_energy_component.h"
#include "game/world/swarm_controller.h"
#include "game/world/tsumuri_trail.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kGreen[4] = {0, 1, 0.2f, 0.6f};

float seconds_since(float then) { return canonical(g_game->m_game_time - then); }

// Samus, then the ball: both, whoever plays.
CEntity* samus() { return game_entities().m_first_player.get(); }
CEntity* ball() { return game_entities().m_second_player.get(); }

CSamusModelUpdaterComponent* model_of(const CEntity* who) { return who ? dynamic_cast<CSamusModelUpdaterComponent*>(who->way(Way::kModelUpdater)) : nullptr; }
CFXComponent* effects_of(const CEntity* who) { return who ? dynamic_cast<CFXComponent*>(who->way(Way::kFX)) : nullptr; }

CAIComponent* ai_of_hitter(const Hit& hit) { return hit.m_by ? dynamic_cast<CAIComponent*>(hit.m_by->way(Way::kAI)) : nullptr; }

// Where they touch, seen from who hits. @ 0x00541E10
Touch touch_of(const Hit& hit) {
    Touch touch;
    touch.m_collider = Handle<Collider>(hit.m_touched), touch.m_edge = hit.m_edge, touch.m_contact = hit.m_contact;
    return touch;
}

// The number of the armor's that has that name; 1 when there is none. @ 0x005A4CDC
float multiplier(const StringId& damage, const char* of = "") {
    char name[256];
    std::snprintf(name, sizeof name, "%s%sConsumptionMultiplier", damage.c_str(), of);
    const CTunableAbilityEnergyShield& numbers = CTunableAbilityEnergyShield::s_tunable;
    const Field* const field = numbers.get_class()->field(StringId(name));
    if (!field) return 1;
    const Value value = field->get(numbers);
    const float* const its = std::get_if<float>(&value);
    return its ? *its : 1.0f;
}

// Less with a better suit, but for poison. In 0x003734F8 and 0x005B77BC
float suit_factor(const CEntity& her, uint32_t kinds) {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kVaria("ITEM_VARIA_SUIT");
    const CTunableAbilityEnergyShield& numbers = CTunableAbilityEnergyShield::s_tunable;
    const auto* const items = dynamic_cast<const CInventoryComponent*>(her.way(Way::kInventory));
    if (!items || kinds & kPoison) return 1;         // FIX (A): the original reads that part through null
    if (items->amount(kGravity) > 0) return numbers.gravity_suit_consumption_factor;
    return items->amount(kVaria) > 0 ? numbers.varia_suit_consumption_factor : 1.0f;
}

}  // namespace

CAbilityEnergyShield* lightning_armor_of_player() {
    static const StringId kAbility("ABILITY"), kArmor("EnergyShield");
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    const auto* const part = player ? dynamic_cast<const CAbilityComponent*>(player->part(kAbility)) : nullptr;
    return part ? dynamic_cast<CAbilityEnergyShield*>(part->ability(kArmor)) : nullptr;
}

bool armor_gives_back(const CEntity& who, const Hit& hit) {
    if (!g_game || game_entities().m_player.get() != &who) return false;
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    return armor && armor->shields(hit);
}

bool armor_had_reaction() {
    const CAbilityEnergyShield* const armor = lightning_armor_of_player();
    return armor && armor->had_reaction();
}

Color CAbilityEnergyShield::color() const { return {0, 1, 0.1f, 1}; }

bool CAbilityEnergyShield::shields(const Hit& hit) const { return state() == kActive && !(hit.m_kinds & (kHeat | kPoison | kLava | kManicMinerDrill)); }

bool CAbilityEnergyShield::was_just_hit_by(const Hit& hit) const {
    const CEntity* const last = m_hit_by.get();
    return last && last == hit.m_by && seconds_since(m_hit_at) < kSameAgainAfter;
}

void CAbilityEnergyShield::begin_active() {
    static const StringId kSound("actors/samus/ener_shieldinit.wav"), kGroup("ENERSHIELDENTER");
    CAbility::begin_active();
    CEntity& her = whose();
    if (CScriptComponent* const script = script_of(her); script && m_states.before() != kUnavailable) script->call_own("OnAbilityESBegin");
    keep_sound_pitch(sound_of(her, kSound, {.volume = 1, .near = 500, .far = 5000, .pitch = 1, .group = &kGroup}));
    if (CLifeComponent* const life = life_of(her)) life->m_not_hurt_for = 0;
    m_is_seen = false;
}

void CAbilityEnergyShield::step_active(float) {
    static const StringId kSound("actors/samus/ener_shieldloop.wav");
    if (m_is_seen && sound_is_heard(m_hum)) return;
    if (std::bit_cast<int32_t>(m_seconds) < std::bit_cast<int32_t>(0.07f)) return;
    m_is_seen = true;
    show(true);
    if (!sound_is_heard(m_hum)) m_hum = sound_of(whose(), kSound, {.volume = 1, .near = 500, .far = 2000, .pitch = 1, .loops = true});
}

void CAbilityEnergyShield::end_active() {
    static const StringId kSound("actors/samus/ener_shieldend.wav"), kGroup("ENERSHIELDEXIT"), kHum("actors/samus/ener_shieldloop.wav");
    show(false);
    CEntity& her = whose();
    if (CScriptComponent* const script = script_of(her); script && m_states.soon() != kUnavailable) script->call_own("OnAbilityESEnd");
    keep_sound_pitch(sound_of(her, kSound, {.volume = 1, .near = 500, .far = 5000, .pitch = 1, .group = &kGroup}));
    end_sound_of(her, kHum, 1.0f);
    m_hum = 0;
    show_hit(false);
}

void CAbilityEnergyShield::step(float delta) {
    CAbility::step(delta);
    if (m_effect_left > 0) {
        m_effect_left = canonical(m_effect_left - delta);
        if (m_effect_left <= 0) show_hit(false);
    }
    if (m_flash_left > 0) {
        m_flash_left = canonical(m_flash_left - delta);
        const bool just_hit = m_flash_left >= canonical(kFlashes - canonical(kFlashes * 0.1f));
        if ((!just_hit || m_hit_without_reaction) && (++m_flash_steps > 2 || m_flash_left <= 0)) m_flash_steps = 0, flash();
    }
    if (sound_is_heard(m_crackle)) place_sound(m_crackle, whose().place.place());
}

void CAbilityEnergyShield::show(bool on) {
    static const StringId kBasic("C01_LABasic_Ch"), kUpgrade("C01_LAUpgrade_Ch"), kOnBall("LABasic");
    static constexpr float kNone[4] = {0, 0, 0, 1}, kShade[4] = {0, 0, 0, 0.5f}, kUsualShade[4] = {0x1.191918p-1f, 0x1.191918p-2f, 0x1.191918p-2f, 0.5f};
    constexpr float kSeconds = 0.15f;
    if (auto* const model = model_of(samus())) {
        model->show_part(kBasic, on);
        model->show_part(kUpgrade, on);
        model->mix_suit_colors(on ? kGreen : kNone, on ? kShade : kUsualShade, kSeconds);
    }
    if (auto* const model = model_of(ball())) model->mix_suit_colors(on ? kGreen : kNone, on ? kShade : kUsualShade, kSeconds);
    if (auto* const effects = effects_of(ball())) effects->enable(kOnBall, on, false);
}

void CAbilityEnergyShield::show_hit(bool on) {
    static const StringId kLightning("lightningarmor");
    for (const CEntity* const each : {samus(), ball()})
        if (CFXComponent* const effects = effects_of(each)) effects->enable(kLightning, true, false), effects->activate(kLightning, on, false);
}

// The original changes between two colors here that are the same, so there is nothing to see but the first time.
void CAbilityEnergyShield::flash() {
    static const StringId kMaterial("MP_EnergyShieldMtl00");
    for (const CEntity* const each : {samus(), ball()})
        if (auto* const model = model_of(each))
            if (DrawnModel* const drawn = model->drawn_model()) drawn->set_mix_color(kMaterial, 0, kGreen);
}

ElectrifiedReaction CAbilityEnergyShield::reaction_to(const Hit& hit) const {
    using R = ElectrifiedReaction;
    if (!hit.m_by) return R::kNone;
    const CEntity& who = *hit.m_by;
    if (who.way(Way::kAnimation)) {
        int32_t said = 0;
        const ActionCall::Span* const tag = action_tag(who, "Lightning Armor Behavior");
        if (tag && tag->arguments && tag->arguments->get(name_hash("Reaction"), &said) && R(said) != R::kUnset) return R(said);
        if (action_has(who, "Electrified")) return R::kLoop;
    }
    R its = R::kNoneFromHer;
    if (const auto* const ai = dynamic_cast<const CAIComponent*>(who.way(Way::kAI)); ai && ai->own()) its = ai->own()->reaction_to_armor(hit);
    else if (who.way(Way::kTrigger)) its = R::kNone;
    else if (const auto* const shot = dynamic_cast<const CWeaponMovement*>(who.way(Way::kMovement)); shot && shot->settings)
        its = R(static_cast<const CCharClassWeaponMovement*>(shot->settings)->m_lightning);
    else if (swarm_controller_of(who)) its = R::kImpact;
    return its == R::kUnset ? R::kNone : its;
}

void CAbilityEnergyShield::burst(const Vector3& at, const Vector3& way) {
    static const StringId kEffect("system/fx/generic/energyblock.bcptl");
    const Vector3 there{canonical(at.x + canonical(way.x * 50)), canonical(at.y + canonical(way.y * 50)), canonical(at.z + canonical(way.z * 50))};
    shared_effects().fire(kEffect, there, {0, 0, crt::f32_atan2(way.y, way.x)}, whose().drift_factor, {1, 1, 1});
}

void CAbilityEnergyShield::stop_push(Hit& hit) {
    if (CAIComponent* const ai = ai_of_hitter(hit)) ai->armor_pushes(whose(), 0, CTunableAbilityEnergyShield::s_tunable.damage_on_electrified_push, touch_of(hit));
    hit.m_without_reaction = true, hit.m_always_reacts = false;
    if (hit.m_contact.m_says & Contact::kNormal) {
        const Vector3& at = hit.m_contact.m_at;
        Vector3 way = hit.m_contact.m_normal;
        if (hit.m_by_collider) {
            const auto& rows = hit.m_by_collider->m_place.rows;
            way = {canonical(rows[0][3] - at.x), canonical(rows[1][3] - at.y), canonical(rows[2][3] - at.z)};
            const float share = canonical(1.0f / canonical(std::sqrt(canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z))) + 0x1.a36e2ep-14f));
            way = {canonical(way.x * share), canonical(way.y * share), canonical(way.z * share)};
        }
        burst(at, way);
    }
    cost(hit);
}

void CAbilityEnergyShield::stop_electrified(Hit& hit, bool with_action) {
    if (with_action && hit.m_by && !action_has(*hit.m_by, "Electrified")) start_action(*hit.m_by, "electrifiedloop");
    if (CAIComponent* const ai = ai_of_hitter(hit)) ai->shocked(whose(), 0.25f, CTunableAbilityEnergyShield::s_tunable.damage_on_electrified_overlap, touch_of(hit));
    hit.m_without_reaction = true, hit.m_always_reacts = false;
    cost(hit, canonical(suit_factor(whose(), hit.m_kinds) * CTunableAbilityEnergyShield::s_tunable.electrified_overlap_consumption));
}

float CAbilityEnergyShield::price_of(const Hit& hit) const {
    static const StringId kOtherDrool("fDamageTsumuriAlternativeAcidDrool");
    const CTunableAbilityEnergyShield& numbers = CTunableAbilityEnergyShield::s_tunable;
    if (hit.m_kinds & kBrambles) return numbers.brambles_impact_consumption;
    if (hit.m_kinds & kFleechSwarm) return numbers.fleech_swarm_impact_consumption;
    if (hit.m_kinds & kAbsorbing) return numbers.absorbing_impact_consumption;
    if (hit.m_kinds & kInsideQueen) return numbers.inside_queen_impact_consumption;
    if (hit.m_kinds & kTsumuriAcidDrool)
        return hit.m_damage_name == kOtherDrool ? numbers.tsumuri_alternative_acid_drool_impact_consumption : numbers.tsumuri_acid_drool_impact_consumption;
    return hit.m_damage_name.empty() ? numbers.default_impact_consumption : canonical(numbers.default_impact_consumption * multiplier(hit.m_damage_name));
}

// Left out: that a reserve of Aeion counts too (0x005BD534).
float CAbilityEnergyShield::price_of_blow(const StringId& damage) const {
    const float price = CTunableAbilityEnergyShield::s_tunable.default_impact_consumption;
    if (!m_part->m_electric_costs) return 0;
    return damage.empty() ? price : canonical(price * multiplier(damage, "ElectricMelee"));
}

void CAbilityEnergyShield::struck(CEntity& who) {
    StringId damage;
    if (const auto* const attacks = dynamic_cast<const CAttackComponent*>(who.way(Way::kAttack))) damage = attacks->damage_name();
    else if (const auto* const flies = dynamic_cast<const CWeaponMovement*>(who.way(Way::kMovement)))
        if (const auto* const its = dynamic_cast<const CCharClassWeaponMovement*>(flies->settings)) damage = StringId(its->damage_name());   // FIX (A): the original reads settings through null
    if (const float price = canonical(suit_factor(whose(), 0) * price_of_blow(damage)); price > 0) m_part->use_aeion(price);
    m_hit_by = EntityHandle(&who), m_hit_at = g_game->m_game_time;
}

void CAbilityEnergyShield::countered(const CEntity& who, const Hit* hit) {
    StringId damage;
    if (hit) damage = hit->m_damage_name;
    else if (const auto* const attacks = dynamic_cast<const CAttackComponent*>(who.way(Way::kAttack))) damage = attacks->damage_name();
    if (m_part->m_electric_costs) m_part->use_aeion(price_of_blow(damage));
}

bool CAbilityEnergyShield::had_reaction() const { return seconds_since(m_reaction_at) < kReactsAgainAfter; }

void CAbilityEnergyShield::cost(Hit& hit, float aeion) {
    if (!(aeion > 0)) {
        hit.m_damage = 0;
        return;
    }
    const CSpecialEnergyComponent* const its = aeion_of(whose());
    const float share = canonical((its ? its->amount() : 0.0f) / aeion);
    hit.m_damage = canonical(canonical(hit.m_damage * CTunableAbilityEnergyShield::s_tunable.not_enough_energy_damage_factor) * canonical(1.0f - (share <= 1 ? share : 1.0f)));
    m_part->use_aeion(aeion);
}

void CAbilityEnergyShield::tell(const Hit& hit, bool kept_off, float hit_before) {
    static const StringId kSound("actors/samus/lightningarmour_loop.wav");
    constexpr float kVolume = 0.4f;
    CEntity& her = whose();
    const CFleechSwarmEffectsComponent* const leeches = leeches_on(her);
    const bool of_level = hit.m_by && (hit.m_by->way(Way::kTrigger) || dynamic_cast<const CTsumuriAcidDroolCollision*>(hit.m_by->way(Way::kCollision)));
    const bool goes_on = kept_off && (of_level || (leeches && leeches->m_state != CFleechSwarmEffectsComponent::State::kNone));
    bool is_new = false;
    if (goes_on) {
        is_new = std::bit_cast<int32_t>(seconds_since(hit_before)) > std::bit_cast<int32_t>(1.0f);
        if (!sound_is_heard(m_crackle)) {
            sound::Effect what;
            what.file = kSound, what.volume = kVolume, what.pitch = 0.9f, what.fade_in = 0.2f, what.repeats = true;
            m_crackle = begin_sound_at(what, her.place.place(), 500, 3000);
        }
        if (sound_is_heard(m_crackle)) fade_sound_out(m_crackle, kVolume, 0.6f), set_sound_loudness(m_crackle, kVolume);
    }
    if (CScriptComponent* const script = script_of(her)) script->call_own("OnHitBlockedByShield", {goes_on, is_new});
}

HitResult CAbilityEnergyShield::keep_off(Hit& hit) {
    using R = ElectrifiedReaction;
    if (!shields(hit)) return HitResult::kNothing;
    if (hit.m_by && m_part->strikes_who_touches(*hit.m_by)) return HitResult::kCannotBeHurt;

    const bool may_react = !hit.m_without_reaction && (hit.m_whatever || seconds_since(m_reaction_at) >= kReactsAgainAfter);
    const float now = g_game->m_game_time;
    switch (reaction_to(hit)) {
        case R::kNone:
            if (!hit.m_without_reaction && !may_react) {
                hit.m_without_reaction = true;       // free
                break;
            }
            if (may_react) m_reaction_at = now;
            cost(hit);
            break;
        case R::kPush: stop_push(hit); break;
        case R::kImpact:
            if (CAIComponent* const ai = ai_of_hitter(hit)) ai->armor_throws(whose());
            else if (CSwarmControllerComponent* const swarm = hit.m_by ? swarm_controller_of(*hit.m_by) : nullptr) swarm->meets_armor(whose(), hit);
            hit.m_without_reaction = true, hit.m_always_reacts = false;
            if (hit.m_contact.m_says & Contact::kNormal) burst(hit.m_contact.m_at, hit.m_contact.m_normal);
            cost(hit);
            break;
        case R::kLoop: stop_electrified(hit, true); break;
        case R::kNoAction: stop_electrified(hit, false); break;
        case R::kNoneFromHer:
            if (may_react) m_reaction_at = now;
            if (may_react || hit.m_without_reaction) cost(hit);
            hit.m_without_reaction = true, hit.m_always_reacts = false;
            break;
        case R::kUnset: break;
    }

    const float hit_before = m_hit_at;
    if (const CLifeComponent* const its = hit.m_by ? life_of(*hit.m_by) : nullptr; hit.m_by && !(its && its->is_dead())) m_hit_by = EntityHandle(hit.m_by), m_hit_at = now;
    // She may have run out of Aeion just now.
    const bool kept_off = state() == kActive && (hit.m_without_reaction || hit.m_damage == 0);
    tell(hit, kept_off, hit_before);
    m_effect_left = kReactsAgainAfter;
    show_hit(true);
    if (!hit.m_without_reaction) flash();
    m_flash_left = kFlashes;
    m_hit_without_reaction = hit.m_without_reaction;
    return kept_off ? HitResult::kShielded : HitResult::kNothing;
}

}  // namespace msr::game
