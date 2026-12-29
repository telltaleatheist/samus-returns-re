#include "game/world/frozen_component.h"

#include <iterator>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/collision_component.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_pieces.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassFrozenComponent::s_class = a_class<CCharClassFrozenComponent, CCharClassComponent>("CCharClassFrozenComponent");
constinit CClass CFrozenComponent::s_class = a_class<CFrozenComponent, CComponent>("CFrozenComponent");

void CCharClassFrozenComponent::declare(Declare<CCharClassFrozenComponent>& d) {
    using C = CCharClassFrozenComponent;
    d.field<&C::m_absorbs_ice>("m_bAbsorbIceImpact", false);
    d.field<&C::m_goes_to_pieces>("m_bShouldDeadAsCasquery", true);
    d.field<&C::m_thaws_by_action>("m_bShouldPlayUnfreeze", true);
    d.field<&C::m_ice_model>("m_sFxIceModel", "");
    d.field<&C::m_charged_ice_model>("m_sFxIceChargedModel", "");
    d.field<&C::m_ice_scale>("m_fFXIceBaseScale", 1.2f);
    d.field<&C::m_shakes_for>("m_fFrozenInFrameShakeTime", 0.33f);
    d.field<&C::m_shakes_by>("m_fFrozenInFrameShakeDistance", 3.0f);
    d.field<&C::m_keeps_damage>("m_bIgnoreFrozenDamageMult", false);
    d.field<&C::m_extra_material>("m_sExtraFrozenMaterial", "");
    d.field<&C::m_extra_charged_color_r>("m_fExtraChargedFrozenColorR", 0.52f);
    d.field<&C::m_extra_charged_color_g>("m_fExtraChargedFrozenColorG", 0.73f);
    d.field<&C::m_extra_charged_color_b>("m_fExtraChargedFrozenColorB", 0.83f);
    d.field<&C::m_extra_charged_color_a>("m_fExtraChargedFrozenColorA", 0.35f);
    d.field<&C::m_extra_color_r>("m_fExtraFrozenColorR", 0.0f);
    d.field<&C::m_extra_color_g>("m_fExtraFrozenColorG", 0.66f);
    d.field<&C::m_extra_color_b>("m_fExtraFrozenColorB", 0.07f);
    d.field<&C::m_extra_color_a>("m_fExtraFrozenColorA", 0.0f);
    d.field<&C::m_extra_thaw_color_r>("m_fExtraUnfreezeColorR", 0.0f);
    d.field<&C::m_extra_thaw_color_g>("m_fExtraUnfreezeColorG", 0.25f);
    d.field<&C::m_extra_thaw_color_b>("m_fExtraUnfreezeColorB", 0.5f);
    d.field<&C::m_extra_thaw_color_a>("m_fExtraUnfreezeColorA", 0.35f);
    d.field<&C::m_extra_usual_color_r>("m_fExtraDefaultColorR", 0.0f);
    d.field<&C::m_extra_usual_color_g>("m_fExtraDefaultColorG", 0.34f);
    d.field<&C::m_extra_usual_color_b>("m_fExtraDefaultColorB", 0.28f);
    d.field<&C::m_extra_usual_color_a>("m_fExtraDefaultColorA", 0.1f);
    d.field<&C::m_extra_charged_color_acc1>("m_fExtraChargedFrozenColorACC1", 0.0f);
    d.field<&C::m_extra_color_acc1>("m_fExtraFrozenColorACC1", 1.0f);
    d.field<&C::m_extra_thaw_color_acc1>("m_fExtraUnfreezeColorACC1", 1.0f);
    d.field<&C::m_extra_usual_color_acc1>("m_fExtraDefaultColorACC1", 1.0f);
}
void CFrozenComponent::declare(Declare<CFrozenComponent>& d) { d.field<&CFrozenComponent::m_restores_action>("m_bRestoreAnimationAfterFrozen", false); }

namespace {

using Numbers = CTunableFrozenComponent;
constexpr struct {
    const char* creature;
    float Numbers::*charged;
    float Numbers::*usual;
} kSeconds[] = {
    {"chuteleech", &Numbers::chute_leech_charged, &Numbers::chute_leech},
    {"drivel", &Numbers::drivel_charged, &Numbers::drivel},
    {"drivelstronger", &Numbers::drivel_stronger_charged, &Numbers::drivel_stronger},
    {"gawron", &Numbers::gawron_charged, &Numbers::gawron},
    {"glowfly", &Numbers::glow_fly_charged, &Numbers::glow_fly},
    {"glowflypuzzle", &Numbers::glow_fly_puzzle_charged, &Numbers::glow_fly_puzzle},
    {"gravitt", &Numbers::gravitt_charged, &Numbers::gravitt},
    {"gravittadamant", &Numbers::gravitt_adamant_charged, &Numbers::gravitt_adamant},
    {"gullugg", &Numbers::gullugg_charged, &Numbers::gullugg},
    {"gulluggstronger", &Numbers::gullugg_stronger_charged, &Numbers::gullugg_stronger},
    {"gulluggelectric", &Numbers::gullugg_electric_charged, &Numbers::gullugg_electric},
    {"halzyn", &Numbers::halzyn_charged, &Numbers::halzyn},
    {"hornoad", &Numbers::hornoad_charged, &Numbers::hornoad},
    {"hornoadstronger", &Numbers::hornoad_stronger_charged, &Numbers::hornoad_stronger},
    {"metroid", &Numbers::metroid_charged, &Numbers::metroid},
    {"moheek", &Numbers::moheek_charged, &Numbers::moheek},
    {"moheekwall", &Numbers::moheek_wall_charged, &Numbers::moheek_wall},
    {"moto", &Numbers::moto_charged, &Numbers::moto},
    {"motostronger", &Numbers::moto_stronger_charged, &Numbers::moto_stronger},
    {"ramulken", &Numbers::ramulken_charged, &Numbers::ramulken},
    {"ramulkenstronger", &Numbers::ramulken_stronger_charged, &Numbers::ramulken_stronger},
    {"rockicicle", &Numbers::rock_icicle_charged, &Numbers::rock_icicle},
    {"tsumuri", &Numbers::tsumuri_charged, &Numbers::tsumuri},
    {"tsumurialternative", &Numbers::tsumuri_alternative_charged, &Numbers::tsumuri_alternative},
};

constexpr const char* kFullBody = "FullBody";

bool in_frame(const CEntity& entity) { return action_has(entity, "Freeze In Frame"); }
// How much of a time has gone by, from 0 to 1.
float share_of(float at, float whole) {
    const float share = canonical(at / whole);
    return share <= 0 ? 0 : share >= 1 ? 1 : share;
}
void play(const CEntity& entity, const char* action) { start_action(entity, action, kOnlyAfter); }

}  // namespace

CFrozenComponent* frozen_of(const CEntity& entity) { return dynamic_cast<CFrozenComponent*>(entity.way(Way::kFrozen)); }

bool is_frozen(const CEntity& entity) {
    const CFrozenComponent* const its = frozen_of(entity);
    return its && its->is_frozen();
}

const CCharClassFrozenComponent* CFrozenComponent::own() const { return dynamic_cast<const CCharClassFrozenComponent*>(settings); }

void CFrozenComponent::pre_begin_play() {
    m_thaw_seconds = 0;
    m_seconds_charged = 10, m_seconds = 6;
    for (const auto& each : kSeconds) {
        if (!entity->actor_class || !(entity->actor_class->name == StringId(each.creature))) continue;
        m_seconds_charged = Numbers::s_tunable.*each.charged, m_seconds = Numbers::s_tunable.*each.usual;
        break;
    }
    const CAnimationComponent* const its = animation_of(*entity);
    if (const Action* const thaws = its ? its->find_action(StringId(kFullBody), m_thaw_action, false) : nullptr) m_thaw_seconds = thaws->seconds;
    keep_extra_color();
}

void CFrozenComponent::put_away() {
    end_flash();
    end_sound(*entity, m_melts, 0.1f);
}

void CFrozenComponent::renew() {
    CComponent::renew();
    m_was_charged = false;
    end_flash();
}

HitResult CFrozenComponent::hit(Hit& hit) {
    if (action_has(*entity, "Ignore Freeze")) return HitResult::kCannotBeHurt;
    if (is_frozen()) {
        hit.m_damage = canonical(factor(hit.m_kinds) * hit.m_damage);
        const CCharClassFrozenComponent* const its = own();
        if (its && its->m_goes_to_pieces) hit.m_without_action = true;
        hit.m_without_reaction = hit.m_without_turn = true;
    }
    return hit.m_by ? freeze(hit.m_kinds) : HitResult::kNothing;
}

// The first kind that counts, of several.
float CFrozenComponent::factor(uint32_t kinds) const {
    const Numbers& numbers = Numbers::s_tunable;
    const CCharClassFrozenComponent* const its = own();
    if (its && its->m_keeps_damage) return 1.0f;
    struct Row {
        uint32_t kind;
        float Numbers::*factor;
    };
    static constexpr Row kBoosted[] = {{kPlasmaBeam, &Numbers::plasma_beam_boost_damage_factor}, {kSpazerBeam, &Numbers::spazer_beam_boost_damage_factor}, {kWaveBeam, &Numbers::wave_beam_boost_damage_factor}};
    static constexpr Row kUsual[] = {{kIceBeam, &Numbers::ice_beam_damage_factor}, {kGrappleBeam, &Numbers::grapple_beam_damage_factor}, {kPlasmaBeam, &Numbers::plasma_beam_damage_factor},
                                     {kSpazerBeam, &Numbers::spazer_beam_damage_factor}, {kWaveBeam, &Numbers::wave_beam_damage_factor}, {kPowerBeam, &Numbers::power_beam_damage_factor},
                                     {kMissile, &Numbers::missile_damage_factor}, {kSuperMissile, &Numbers::super_missile_damage_factor}, {kSpiderImpulse, &Numbers::spider_impulse_damage_factor},
                                     {kBomb, &Numbers::bomb_damage_factor}};
    const auto first = [&](const auto& rows) {
        for (const Row& each : rows)
            if (kinds & each.kind) return numbers.*each.factor;
        return 1.0f;
    };
    return kinds & kWeaponBoost ? first(kBoosted) : first(kUsual);
}

// Another plain shot begins its time anew, but not while a charged one's lasts.
HitResult CFrozenComponent::freeze(uint32_t kinds) {
    if (!(kinds & kIceBeam) || kinds & kSpinAttack) return HitResult::kNothing;
    const CCharClassFrozenComponent* const its = own();
    const HitResult result = !is_frozen() || (its && its->m_absorbs_ice) ? HitResult::kHurt : HitResult::kNothing;
    m_was_charged = kinds & kChargeBeam;
    if (m_was_charged) {
        set_state(in_frame(*entity) ? State::kChargedInFrame : State::kCharged, true);
    } else {
        if (m_state == State::kCharged || m_state == State::kChargedInFrame) return result;
        set_state(its && !its->m_thaws_by_action ? State::kThawsAtOnce : in_frame(*entity) ? State::kInFrame : State::kFrozen, true);
    }
    if (auto* const moves = dynamic_cast<CEnemyMovement*>(entity->way(Way::kEnemyMovement))) moves->was_frozen();
    return result;
}

void CFrozenComponent::leave_state(State to) {
    CAnimationComponent* const its = animation_of(*entity);
    if (m_state == State::kNot) {
        if (its) {
            const Action* const action = its->action_in(kFullBody);
            m_action_before = action ? action->name : StringId();
            m_seconds_before = its->seconds_in(kFullBody);
        }
        if (CComponent* const moves = entity->way(Way::kMovement)) moves->enable(false);
    } else if (m_state == State::kInFrame) {
        if (to != State::kInFrame) end_in_frame();
    } else if (m_state == State::kChargedInFrame && its) {
        its->hold(false);
    }
}

void CFrozenComponent::end_in_frame() {
    CAnimationComponent* const its = animation_of(*entity);
    if (its) its->hold(false);
    if (its && action_has(*entity, "Fall After Frozen")) fall();
    end_sound(*entity, m_melts, 0.1f);
}

// FIX (A): without a movement the original writes through null.
void CFrozenComponent::fall() {
    if (auto* const moves = dynamic_cast<CMovementComponent*>(entity->way(Way::kMovement)); moves && !moves->in_air) {
        moves->in_air = true;
        moves->air_changed();
    }
    if (has_action(*entity, "fall")) play(*entity, "fall");
}

void CFrozenComponent::set_state(State to, bool again) {
    if (m_state == to && !again) return;
    leave_state(to);
    m_state = to, m_for = 0;
    const bool charged = to == State::kCharged || to == State::kChargedInFrame;
    show_ice(0, to != State::kNot && to != State::kGoesToPieces);
    show_ice(1, charged);
    if (to == State::kNot || to == State::kThaws) end_cold();
    if (to == State::kNot) show(Shade::kUsual);
    switch (to) {
        case State::kNot: return thaw();
        case State::kThaws: return play(*entity, m_thaw_action.c_str());
        case State::kGoesToPieces: return go_to_pieces();
        case State::kFrozen:
        case State::kCharged:
        case State::kThawsAtOnce: play(*entity, m_action.c_str()); break;
        case State::kInFrame:
        case State::kChargedInFrame:
            if (CAnimationComponent* const its = animation_of(*entity)) its->hold(true);
            break;
    }
    show(charged ? Shade::kCharged : Shade::kFrozen);
    place_ice(0);
    if (to != State::kThawsAtOnce) begin_cold();
    if (!charged) return;
    place_ice(1);
    if (auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->follow_action();
}

// Left out: what a Metroid's AI does then (0x0036A5F0).
void CFrozenComponent::thaw() {
    if (CComponent* const moves = entity->way(Way::kMovement)) moves->enable(true);
    if (const CLifeComponent* const life = life_of(*entity); m_restores_action && life && !life->is_dead()) {
        play(*entity, m_action_before.c_str());
        if (CAnimationComponent* const its = animation_of(*entity)) its->set_time_in(kFullBody, m_seconds_before);
    }
    if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->thawed();
}

void CFrozenComponent::go_to_pieces() {
    static const StringId kPiece("ice_casquery");
    fly_off_in_pieces(*entity, kPiece, 5, {-1200, -100, -100}, {1200, 1200, 3000});
    static const StringId kFirst("weapons/ice_explode_01.wav"), kSecond("weapons/ice_explode_02.wav");
    sound_of(*entity, any_of({&kFirst, &kSecond}), {.volume = 1, .near = 500, .far = 3000, .pitch = 1, .follows = false, .ends_with_entity = false});
    if (CDropComponent* const drops = drop_of(*entity)) drops->fall(drops->m_usual);
    game_entities().delete_later(*entity);
}

void CFrozenComponent::step(float delta) {
    CComponent::step(delta);
    if (!enabled()) return;
    const CLifeComponent* const life = life_of(*entity);
    const CCharClassFrozenComponent* const its = own();
    if (life && life->is_dead() && is_frozen()) set_state(its && !its->m_goes_to_pieces ? State::kNot : State::kGoesToPieces, false);
    m_for = canonical(m_for + delta);
    const auto over = [this](float seconds) { return !crt::lt_or_nan(m_for, seconds); };
    switch (m_state) {
        case State::kNot:
        case State::kGoesToPieces: break;
        case State::kThaws: {
            place_ice(0);
            const CAnimationComponent* const animation = animation_of(*entity);
            if (!animation || !animation->m_tree || !plays_action(*entity, m_thaw_action.c_str()) || animation->is_over()) set_state(State::kNot, false);
            break;
        }
        case State::kFrozen: {
            constexpr float kMetroidSeconds = 1.5f;
            const float all = entity->actor_class && entity->actor_class->name == StringId("metroid") ? kMetroidSeconds : m_seconds;
            const float left = canonical(all - m_thaw_seconds), seconds = 0 > left ? 0 : left;
            show_melting(seconds > 0 ? share_of(m_for, seconds) : 1);
            if (over(seconds)) set_state(State::kThaws, false);
            break;
        }
        case State::kCharged:
        case State::kChargedInFrame: {
            const float seconds = canonical(m_seconds_charged - m_seconds);
            show_charge_ending(share_of(m_for, seconds));
            if (over(seconds)) set_state(m_state == State::kCharged ? State::kFrozen : State::kInFrame, false);
            break;
        }
        case State::kInFrame: {
            show_melting(m_seconds > 0 ? share_of(m_for, m_seconds) : 1);
            static const StringId kMelts("generic/ice_unfreeze_02.wav");
            if (!sound_is_heard(m_melts) && !crt::lt_or_nan(m_for, canonical(m_seconds - 1.0f))) m_melts = sound_of(*entity, kMelts, {.volume = 0.9f, .near = 200, .far = 1150, .pitch = 1.3f, .loops = true});
            // A model that doesn't tremble begins to, also when the time is over already. So it thaws in the first step after that time in which its model still trembles.
            auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
            const float shakes_for = its ? its->m_shakes_for : 0, by = its ? its->m_shakes_by : 0;
            if (shakes_for > 0 && by > 0 && !crt::gt_or_nan(canonical(m_seconds - shakes_for), m_for) && model && !crt::gt_or_nan(model->m_shakes_for, 0)) model->shake(shakes_for, by);
            else if (!crt::gt_or_nan(m_seconds, m_for)) {
                burst();
                static const StringId kBursts("weapons/ice_explode_02.wav");
                sound_of(*entity, kBursts, {.volume = 0.3f, .near = 400, .far = 1900, .pitch = 2});
                set_state(State::kNot, false);
            }
            break;
        }
        case State::kThawsAtOnce:
            show_melting(share_of(m_for, m_seconds));
            if (over(m_seconds)) set_state(State::kNot, false);
            break;
    }
    if (m_flash_left > 0 && (m_flash_left = canonical(m_flash_left - delta)) <= 0) end_flash();
}

}  // namespace msr::game
