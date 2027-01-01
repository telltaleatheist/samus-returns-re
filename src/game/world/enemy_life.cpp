#include "game/world/enemy_life.h"

#include <cmath>
#include <string>
#include <variant>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shared_effects.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/boss_ai.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/frozen_component.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/item_life.h"
#include "game/world/movement.h"
#include "game/world/player_info.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassEnemyLifeComponent::s_class = a_class<CCharClassEnemyLifeComponent, CCharClassComponent>("CCharClassEnemyLifeComponent");
constinit CClass CEnemyLifeComponent::s_class = a_class<CEnemyLifeComponent, CCharacterLifeComponent>("CEnemyLifeComponent");

// @ 0x00411200
void CCharClassEnemyLifeComponent::declare(Declare<CCharClassEnemyLifeComponent>& d) {
    using C = CCharClassEnemyLifeComponent;
    d.property<&C::m_power_beam>("m_fPowerBeamFactor", 1.0f);
    d.property<&C::m_wave_beam>("m_fWaveBeamFactor", 1.0f);
    d.property<&C::m_spazer_beam>("m_fSpazerBeamFactor", 1.0f);
    d.property<&C::m_plasma_beam>("m_fPlasmaBeamFactor", 1.0f);
    d.property<&C::m_ice_beam>("m_fIceBeamFactor", 1.0f);
    d.property<&C::m_charge_beam>("m_fChargeBeamFactor", 1.0f);
    d.property<&C::m_weapon_boost>("m_fWeaponBoostFactor", 1.0f);
    d.property<&C::m_missile>("m_fMissileFactor", 1.0f);
    d.property<&C::m_super_missile>("m_fSuperMissileFactor", 1.0f);
    d.property<&C::m_bomb>("m_fBombFactor", 1.0f);
    d.property<&C::m_screw_attack>("m_fScrewAttackFactor", 1.0f);
    d.property<&C::m_spin_attack>("m_fSpinAttackFactor", 1.0f);
    d.property<&C::m_dies_of_power_bombs>("m_bShouldDieWithPowerBomb", true);
    d.property<&C::m_flash_for>("m_fDamageFXTime", 0.15f);
    d.property<&C::m_least_between_sounds>("m_fMinTimeBetweenDamageSoundCallback", 0.1f);
    d.property<&C::m_most_between_sounds>("m_fMaxTimeBetweenDamageSoundCallback", 0.2f);
    d.property<&C::m_immune_effect>("m_bUseImmuneFX", true);
    d.property<&C::m_never_turns>("m_bIgnoreRotateToInstigator", false);
}

float CCharClassEnemyLifeComponent::factor(uint32_t kinds) const { return weapon_factor(*this, kinds); }

void CEnemyLifeComponent::declare(Declare<CEnemyLifeComponent>& d) {
    using C = CEnemyLifeComponent;
    d.field<&C::m_hurt_back_action>("m_sImpactBackAnim", "");
    d.field<&C::m_death_back_action>("m_sDeadBackAnim", "");
    d.field<&C::m_death_air_action>("m_sDeadAirAnim", "");
    d.field<&C::m_death_air_back_action>("m_sDeadAirBackAnim", "");
}

const CCharClassEnemyLifeComponent* CEnemyLifeComponent::own() const { return dynamic_cast<const CCharClassEnemyLifeComponent*>(settings); }

// Its AI part has the name of a tunable number: 0 for a name that there isn't, and for none.
void CEnemyLifeComponent::take_from_ai() {
    static const StringId kAi("AI");
    const CComponent* const ai = entity->part(kAi);
    const CCharClassComponent* const settings = ai ? ai->settings : nullptr;
    const auto* const its = dynamic_cast<const CCharClassAIComponent*>(settings);
    const auto* const unported = dynamic_cast<const UnportedPart*>(settings);
    if (!its && !unported) return;
    CTunableCharClassAIComponent& lives = CTunableCharClassAIComponent::s_tunable;
    const std::string name = its ? its->m_life.c_str() : unported->text_setting("sLife");
    const Field* const named = name.empty() ? nullptr : lives.get_class()->field(StringId(name.c_str()));
    const Value value = named ? named->get(lives) : Value(0.0f);
    const float* const life = std::get_if<float>(&value);
    m_most = m_life = life ? *life : 0.0f;
    m_state = State::kAlive;
}

void CEnemyLifeComponent::pre_begin_play() {
    CCharacterLifeComponent::pre_begin_play();
    take_from_ai();
}

namespace {
CAIComponent* ai_of(const CEntity& entity) { return dynamic_cast<CAIComponent*>(entity.way(Way::kAI)); }
const StringId& damage_so_far() {
    static const StringId kName("fAccumulatedDamage");
    return kName;
}
}  // namespace

void CEnemyLifeComponent::renew() {
    CCharacterLifeComponent::renew();
    take_from_ai();
    m_died_of = 0;
    m_died_specially = m_died_charging = false;
    m_since_sound = -1.0f;
    m_next_sound = 0;
    m_is_being_hit = false;
    if (CAIComponent* const ai = ai_of(*entity)) ai->m_values.set(CAIComponent::section(), damage_so_far(), 0.0f);
    end_flash();
}

void CEnemyLifeComponent::step(float delta) {
    CCharacterLifeComponent::step(delta);
    if (m_since_sound >= 0) m_since_sound = canonical(m_since_sound + delta);
    if (!(m_flash_left > 0)) return;
    m_flash_left = canonical(m_flash_left - delta);
    if (m_flash_left <= 0) end_flash();
}

namespace {
const StringId& block_effect() {
    static const StringId kBlock("system/fx/generic/block.bcptl");
    return kBlock;
}
}  // namespace

bool CEnemyLifeComponent::is_behind(float x) const {
    const float own = entity->place.place().x;
    return entity->place.angles().y > 0 ? x < own : own < x;
}

bool CEnemyLifeComponent::on_side_of(const CEntity* other) const {
    const auto* const own_side = static_cast<const CFactionComponent*>(entity->way(Way::kFaction));
    const auto* const its = other ? static_cast<const CFactionComponent*>(other->way(Way::kFaction)) : nullptr;
    return own_side && its && own_side->m_side == its->m_side;
}

void CEnemyLifeComponent::turn_to_who_hit(Hit& hit) {
    turn_to(hit, false);
    auto* const navigation = static_cast<CAINavigationComponent*>(entity->way(Way::kAINavigation));
    if (!navigation || !hit.m_by) return;
    const Vector3& look = navigation->m_look;
    if (entity->place.angles().y > 0 ? !(look.x < 0) : !(0 < look.x)) return;
    NavigationOrder back;
    back.kind = NavigationOrder::Kind::kNone;
    back.look = Vector3{-look.x, -look.y, -look.z};
    navigation->order(back, false);
}

// Left out: that one with a target part is hurt by the player alone,
// what the attack of who hit it does when the shield keeps it off (its vtable +0x8C, nothing in all), and the script's
// Sound.BlockSound with the shield, which in the game's files plays a sound without a name.
HitResult CEnemyLifeComponent::hit(Hit& hit) {
    m_is_being_hit = true;
    const HitResult result = take_hit(hit);
    m_is_being_hit = false;
    return result;
}

HitResult CEnemyLifeComponent::take_hit(Hit& hit) {
    static const StringId kImpacted("bImpacted"), kDamaged("bDamaged");
    CAIComponent* const ai = ai_of(*entity);
    const CCharClassAIComponent* const minds = ai ? ai->own() : nullptr;
    if (ai) ai->m_values.set(CAIComponent::section(), kImpacted, true);
    if (m_cannot_be_hurt || action_has(*entity, "Ignore Impact")) return HitResult::kNothing;
    const CEntity* const player = game_entities().m_player.get();
    const CLifeComponent* const hers = player ? life_of(*player) : nullptr;
    if (hers && hers->is_dead()) return HitResult::kNothing;

    const CCharClassEnemyLifeComponent* const its = own();
    if (its) hit.m_damage = canonical(hit.m_damage * its->factor(hit.m_kinds));
    if (its && its->m_dies_of_power_bombs && hit.m_kinds & kPowerBomb) {
        hit.m_damage = m_life;
        hit.m6C = hit.m70 = 1.0f;
    } else if (!dynamic_cast<const CBossAIComponent*>(ai) && hit.m_kinds & kChargeBeam && !(hit.m_kinds & kIceBeam) && action_has(*entity, "Crazy")) {
        hit.m_damage = m_life;
    }
    CFrozenComponent* const ice = frozen_of(*entity);
    const bool hears = !ai || !ai->shown_placeholder();
    if (hears && ice && player_info().m_ice_first)
        if (const HitResult answer = ice->hit(hit); answer != HitResult::kNothing) return answer;
    CGrabComponent* const holds = grab_of(*entity);
    if (holds && hit.m_by) holds->was_hit(hit);
    if (hears && minds && minds->asks_about(*entity, hit)) {
        if (minds->ignores(*entity, hit)) return HitResult::kNoHarm;
        if (const HitResult answer = ai->met_hit(hit); answer != HitResult::kNothing) return answer;
    }
    if (ice && !player_info().m_ice_first)
        if (const HitResult answer = ice->hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_contact.m_says & Contact::kAt) m_hit_at = hit.m_contact.m_at;
    if (hit.m_contact.m_says & Contact::kToward) m_hit_toward = hit.m_contact.m_toward;
    if (is_dead()) return HitResult::kNothing;
    if (const ActionCall::Span* const invulnerable = action_tag(*entity, "Invulnerability")) {
        if (invulnerable->arguments) show_block(*invulnerable->arguments);
        return HitResult::kNothing;
    }

    CEnemyShieldComponent* const shield = shield_of(*entity);
    const bool is_shielded = shield && shield->hit(hit) == HitResult::kNoHarm;
    bool reacts = !hit.m_without_reaction && m44 <= 0 && entity->way(Way::kAnimation) && !action_has(*entity, "Ignore Reaction");
    if (hit.m_by && is_behind(hit.m_by->place.place().x) && has_action(*entity, "turn180"))
        reacts = false;
    else if (!on_side_of(hit.m_by) && !hit.m_without_turn && !(its && its->m_never_turns) && !action_has(*entity, "Ignore Rotate To Instigator"))
        turn_to_who_hit(hit);
    if (hit.m_kinds == kSpiderImpulse && minds && minds->m_dies_of_spider_boost) hit.m_damage = m_life;

    const HitResult result = is_shielded ? HitResult::kNoHarm : lose_to(hit);
    if (is_shielded && !reacts) shared_effects().fire(block_effect(), entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
    if (ai) ai->next_preset();
    if (m_life <= 0) {
        if (!action_has(*entity, "Ignore Death")) {
            if (holds) holds->died_of(hit);
            set_state(State::kDead, &hit);
        }
    } else if (reacts) {
        react(hit);
    }
    const auto tell_of_burst = [&](bool kept_off) {
        if (ai && m_life > 0 && hit.m_kinds & kWeaponBoost) ai->met_beam_burst(hit, kept_off);
    };
    if (result == HitResult::kNoHarm) tell_hurt(hit, false), tell_of_burst(true);
    if (result != HitResult::kHurt) return result;
    tell_hurt(hit, true);
    if (ai) {
        if (!ai->shown_placeholder()) ai->was_hurt(hit);
        float so_far = 0;
        ai->m_values.set(CAIComponent::section(), kDamaged, true);
        ai->m_values.get(CAIComponent::section(), damage_so_far(), &so_far);
        ai->m_values.set(CAIComponent::section(), damage_so_far(), canonical(hit.m_damage + so_far));
    }
    flash(hit);
    if (its && !is_frozen(*entity) && (!(m_since_sound >= 0) || m_since_sound >= m_next_sound)) {
        constexpr float kShare = 0x1.0002p-15f;      // 1 / 32767, at 0x00365590
        m_since_sound = 0;
        const float drawn = static_cast<float>(crt::random() & 0x7FFF);
        const float between = canonical(its->m_most_between_sounds - its->m_least_between_sounds);
        m_next_sound = canonical(its->m_least_between_sounds + canonical(between * canonical(drawn * kShare)));
        if (CScriptComponent* const script = script_of(*entity)) script->call_own("LaunchDamageSound");
    }
    tell_of_burst(false);
    return result;
}

// Hit from the front it plays nothing, though its file can name an action for that, m_hurt_action.
void CEnemyLifeComponent::react(const Hit& hit) {
    const uint32_t flags = hit.m_turned ? 0x40 : 0;
    if (!hit.m_action.empty()) {
        start_action(*entity, hit.m_action.c_str(), flags);
    } else if (const ActionCall::Span* const tweak = action_tag(*entity, "Tweak Impact Animation")) {
        StringId other;
        if (tweak->arguments && names_action(*tweak->arguments, &other) && !other.empty()) start_action(*entity, other.c_str(), flags);
    } else if (hit.m_by && !m_hurt_back_action.empty() && is_behind(hit.m_by->place.place().x)) {
        start_action(*entity, m_hurt_back_action.c_str(), flags);
    }
}

void CEnemyLifeComponent::died(State before, const Hit* given) {
    CCharacterLifeComponent::died(before, given);
    const Hit none;
    const Hit& hit = given ? *given : none;
    if (hit.m_kinds) m_died_of = hit.m_kinds;
    entity->drift_factor = CTunableEnemyLifeComponent::s_tunable.death_phase_displacement_factor_override;
    if (entity->way(Way::kAnimation)) {
        m_died_charging = action_has(*entity, "Crazy");
        if (m_died_charging || hit.m_kinds & (kMelee | kWeaponBoost)) m_died_specially = true;
        if (!hit.m_without_action) play_death(hit);
    }
    if (auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement))) moves->speed = {0, 0, 0};
    attack_turns().leave(*entity);
    if (CAIComponent* const ai = ai_of(*entity)) ai->died(hit);
    if (m_died_charging && m_died_of & kChargeBeam) show_stopped(hit);
}

// By a charged shot in the middle of its charge: what Samus's abilities name for that.
void CEnemyLifeComponent::show_stopped(const Hit& hit) const {
    static const StringId kAbilities("ABILITY");
    if (!(hit.m_contact.m_says & Contact::kAt) || !(hit.m_contact.m_says & Contact::kToward)) return;
    const CEntity* const player = game_entities().m_player.get();
    const auto* const abilities = player ? dynamic_cast<const CAbilityComponent*>(player->part(kAbilities)) : nullptr;
    const auto* const its = abilities ? dynamic_cast<const CCharClassAbilityComponent*>(abilities->settings) : nullptr;
    if (!its) return;
    const float turned = crt::f32_atan2(-hit.m_contact.m_toward.y, -hit.m_contact.m_toward.x);
    if (!its->m_kill_effect.empty()) shared_effects().fire(its->m_kill_effect, hit.m_contact.m_at, {0, 0, turned}, entity->drift_factor, {1, 1, 1});
    if (!its->m_kill_sound.empty()) sound_of(*entity, its->m_kill_sound, {.volume = 1, .near = 400, .far = 3000, .pitch = 1.1f});
}

void CEnemyLifeComponent::play_death(const Hit& hit) {
    static const uint32_t kFrame = name_hash("Frame");
    if (const ActionCall::Span* const tweak = action_tag(*entity, "Tweak Death Action")) {
        StringId other("p");                         // the original's own, which no file has
        int32_t frame = 0;
        if (!tweak->arguments) return;
        names_action(*tweak->arguments, &other);
        tweak->arguments->get(kFrame, &frame);
        if (!other.empty()) start_action(*entity, other.c_str(), 0, frame);
        return;
    }
    const bool from_behind = hit.m_contact.m_says & Contact::kAt && entity->place.angles().y != 0 && is_behind(hit.m_contact.m_at.x);
    const auto plays = [this](const StringId& name) { return !name.empty() && start_action(*entity, name.c_str()); };
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (moves && (moves->in_air || moves->is_flying())) {
        if (from_behind && plays(m_death_air_back_action)) return;
        if (plays(m_death_air_action)) return;
    }
    if (from_behind && plays(m_death_back_action)) return;
    if (m_death_action.empty()) return;
    static const StringId kSeenFromSide("CSideEnemyMovement");
    if (moves && is_of(*moves, kSeenFromSide)) {
        plays(m_death_action);
        return;
    }
    const std::string sided = std::string(entity->place.angles().y < 0 ? "left" : "right") + m_death_action.c_str();
    plays(has_action(*entity, sided.c_str()) ? StringId(sided.c_str()) : m_death_action);
}

// The tag of an enemy that nothing hurts can ask for an effect: where it stands, or that far from there toward its target.
void CEnemyLifeComponent::show_block(NamedValues& tag) {
    static const StringId kShows("Launch Block FX"), kToward("Block FX Relative To Player"), kFar("Block FX Relative To Player Radius");
    bool shows = false, toward = false;
    if (!tag.get(kShows.hash(), &shows) || !shows) return;
    float far = 0;                                  // below 0: its own radius
    tag.get(kToward.hash(), &toward);
    tag.get_number(kFar, &far);
    if (far < 0) far = entity->mC0;
    Vector3 at = entity->place.place();
    if (const CEntity* const target = toward ? target_of(*entity) : nullptr) {
        const Vector3 there = target->place.place();
        const float x = canonical(there.x - at.x), y = canonical(there.y - at.y), z = canonical(there.z - at.z);
        const float long_ = canonical(std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z))));
        const float one = canonical(1.0f / canonical(long_ + 0.0001f));
        at = {canonical(at.x + canonical(canonical(x * one) * far)), canonical(at.y + canonical(canonical(y * one) * far)), canonical(at.z + canonical(canonical(z * one) * far))};
    }
    shared_effects().fire(block_effect(), at, {0, 0, 0}, entity->drift_factor, {1, 1, 1});
}

// The original also has a spark for a hit of fire (0x0075E5C8) and a blood of its effects part's own (its +0x5C). The cartridge has no file of the first, nor of the usual blood, and no actor file names another.
void CEnemyLifeComponent::flash(const Hit& hit) {
    static const StringId kEffects("FX"), kBlood("system/fx/generic/blood.bcptl");
    if (!entity->part(kEffects)) return;
    if (hit.m_effect == HitEffect::kBlood) {
        const Vector3& toward = hit.m_contact.m_toward;
        shared_effects().fire(kBlood, hit.m_contact.m_at, angles_to({toward.x, -toward.y, toward.z}), entity->drift_factor, {1, 1, 1});
    }
    const CCharClassEnemyLifeComponent* const its = own();
    CAIComponent* const ai = ai_of(*entity);
    if (!its || (ai && ai->flashes(its->m_flash_for))) return;
    if (its->m_immune_effect) {
        if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->show_struck(its->m_flash_for, 0, false);
    } else {
        m_flash_left = its->m_flash_for;
        if (m_flash_left > 0) show_flash(true);
    }
    if (CFrozenComponent* const ice = frozen_of(*entity)) ice->flash(its->m_flash_for);
}

void CEnemyLifeComponent::end_flash() {
    m_flash_left = 0;
    show_flash(false);
}

// By the fourth number of each material's first color, which stays as it is else.
void CEnemyLifeComponent::show_flash(bool on) {
    CComponent* const updater = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    if (!drawn || !drawn->model()) return;
    for (uint32_t i = 0; i < drawn->model()->m_materials.size(); ++i) {
        const float* const now = drawn->model()->m_materials[i].m_mix[0];
        drawn->set_mix_color(i, 0, {now[0], now[1], now[2], on ? 0.0f : 1.0f});
    }
}

}  // namespace msr::game
