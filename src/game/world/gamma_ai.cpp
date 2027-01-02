#include "game/world/gamma_ai.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/combat/damage_source.h"
#include "game/engine/easing.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_path_following.h"
#include "game/world/animation_component.h"
#include "game/world/arenas.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/flying_pieces.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/nav_mesh.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

constinit CClass CCharClassGammaAIComponent::s_class = a_class<CCharClassGammaAIComponent, CCharClassBaseAlphaAIComponent>("CCharClassGammaAIComponent");
constinit CClass CGammaAIComponent::s_class = a_class<CGammaAIComponent, CBaseAlphaAIComponent>("CGammaAIComponent");
constinit CClass CGammaAttackComponent::s_class = a_class<CGammaAttackComponent, CAIAttackComponent>("CGammaAttackComponent");

void CCharClassGammaAIComponent::declare(Declare<CCharClassGammaAIComponent>& d) {
    using C = CCharClassGammaAIComponent;
    d.property<&C::m_is_evolved>("m_bEvolved", false);
    d.property<&C::m_frozen_for>("m_fFrozenTime", 20.0f);
    d.property<&C::m_frozen_unreached_for>("m_fFrozenNotReachableGrappleTime", 5.0f);
    d.property<&C::m_least_until_landing>("m_fMinTimeToLaunchLanding", 25.0f);
    d.property<&C::m_most_until_landing>("m_fMaxTimeToLaunchLanding", 35.0f);
    d.property<&C::m_least_until_takeoff>("m_fMinTimeToLaunchTakeOff", 15.0f);
    d.property<&C::m_most_until_takeoff>("m_fMaxTimeToLaunchTakeOff", 20.0f);
    d.property<&C::m_least_more_until_takeoff>("m_fMinTimeToForceLaunchTakeOff", 5.0f);
    d.property<&C::m_most_more_until_takeoff>("m_fMaxTimeToForceLaunchTakeOff", 10.0f);
    d.property<&C::m_least_until_flight>("m_fMinTimeToLaunchFlee", 5.0f);
    d.property<&C::m_most_until_flight>("m_fMaxTimeToLaunchFlee", 10.0f);
    d.property<&C::m_flees_of_damage>("m_fFleeDamage", 50.0f);
    d.property<&C::m_flees_most>("m_fFleeMaxDist", 2500.0f);
    d.property<&C::m_flees_least_climbs>("m_iFleeMinNumClimbsToUnfreeze", 1);
    d.property<&C::m_flees_most_climbs>("m_iFleeMaxNumClimbsToUnfreeze", 3);
    d.property<&C::m_thaws_for>("m_fUnfrozenDefaultTime", 3.0f);
    d.property<&C::m_thaws_for_fleeing>("m_fUnfrozenFleeTime", 5.0f);
    d.property<&C::m_thaws_for_held>("m_fUnfrozenGrabTime", 0.5f);
    d.property<&C::m_thaws_on_ground_chance>("m_fUnfrozenToFloorProbability", 0.33f);
    d.property<&C::m_thaws_at_once_chance>("m_fInstantUnfrozenProbability", 0.5f);
    d.property<&C::m_least_pause_flying>("m_fMinNextAttackTimeAir", 1.0f);
    d.property<&C::m_most_pause_flying>("m_fMaxNextAttackTimeAir", 1.5f);
    d.property<&C::m_least_pause>("m_fMinNextAttackTimeGround", 0.0f);
    d.property<&C::m_most_pause>("m_fMaxNextAttackTimeGround", 0.5f);
    d.property<&C::m_discharges_flying_for>("m_fAttackElectricDischargeAirTime", 2.0f);
    d.property<&C::m_discharges_for>("m_fAttackElectricDischargeTime", 2.0f);
    d.property<&C::m_electrifies_for>("m_fAttackElectrifyTime", 5.0f);
    d.property<&C::m_ram_speed>("m_fAttackAerialRammingSpeed", 5000.0f);
    d.property<&C::m_ram_speeds_up>("m_fAttackAerialRammingAccelerationFactor", 3.0f);
    d.property<&C::m_ram_crazy_for>("m_fAttackAerialRammingCrazyTime", 2.5f);
    d.property<&C::m_ram_crazy_of_wall_for>("m_fAttackAerialRammingCollisionCrazyTime", 2.5f);
    d.property<&C::m_climbs_up_from>("m_fClimbUpDistance", 300.0f);
    d.property<&C::m_climbs_down_from>("m_fClimbDownDistance", 125.0f);
    d.property<&C::m_stagger>("m_fStaggerImpulse", 300.0f);
    d.property<&C::m_valve_distance>("m_fValveUseDist", 300.0f);
    d.property<&C::m_valve_waits_for>("m_fValveWaitCulledTime", -1.0f);
    d.property<&C::m_fight_box>("m_vCombatBoundingBoxOffset", {400.0f, 400.0f, 0.0f});
    d.property<&C::m_death_impulse>("m_fDeathImpulse", 800.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/gamma/cameras/death.bccam");
    d.field<&C::m_air_death_camera>("m_sAirDeathCamera", "actors/characters/gamma/cameras/airdeath.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/alpha/cameras/deathclose.bccam");
    d.property<&C::m_core_protected_on_ground>("m_fCoreProtectedTimeAfterFrozenGround", 1.0f);
    d.property<&C::m_core_protected_flying>("m_fCoreProtectedTimeAfterFrozenAir", 0.5f);
    d.property<&C::m_hit_speed_chance>("m_fImpactSpeedModifierProbability", 0.0f);
    d.property<&C::hit_speed, &C::set_hit_speed>("m_fImpactSpeedModifier", 2.0f);
    d.property<&C::m_hit_speed_for>("m_fImpactSpeedModifierTime", 0.56f);
    d.field<&C::m_hit_speed_curve>("m_sImpactSpeedModifierFunction", "2ais");
    d.property<&C::m_discharge_cone>("m_fAttackElectricDischargeAirConeRotation", 45.0f);
    d.field<&C::m_pulse_damage>("m_sAttackElectricPulseDamageID", "fDamageGammaElectricPulse");
    d.field<&C::m_pulse>("m_sPulseCharClass", "gammaelectricpulse");
    d.field<&C::m_plasma_effect>("m_sPlasmaProtectionFX", "");
    d.field<&C::m_missile_plasma_effect>("m_sMissilePlasmaProtectionFX", "");
    d.property<&C::m_stagger_damage>("m_fDamageToStagger", 250.0f);
    d.property<&C::m_stagger_pause>("m_fTimeBetweenStagger", 8.0f);
}

void CCharClassGammaAIComponent::set_defaults() {
    CCharClassBaseAlphaAIComponent::set_defaults();
    m_follows = Follows::kGround;
    m_hears_all_blocks = true;
    m_reaches_hanging = 45.0f;
}

void CCharClassGammaAIComponent::after_reading() {
    CCharClassBaseAlphaAIComponent::after_reading();
    m_chooses_ahead = true;
    m_leaves_path = false;
    m_past_path = 60;
}

void CCharClassGammaAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_other_way = true,
                       .m_other_side = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = m_camera_from, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
    m_air_death_cameras = m_death_cameras;
    m_air_death_cameras.m_from_afar.m_file = m_air_death_camera;
}

namespace {

const StringId kIceMaterial("MP_TransCubeMtl00_00"), kCoreProtected("coreprotected");
constexpr const char* kLightning[] = {"lightningcore", "outcorelightning"};   // around its core
constexpr const char* kFangs[] = {"lightningfangc", "lightningfangl", "lightningfangr", "lightninghead"};   // 0x007858C4, in its mouth
constexpr const char* kShell[] = {"MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01"};   // the lightning on it
constexpr const char* kShellPart = "C01_Electricity_Ch";
constexpr const char* kIce[] = {"iceparticles", "icemodelcomplete", "icemodel"};

void add_presets_to(CCharClassAttack& attack, float least_pause, float most_pause, float again_after, bool looks_to_target, float chance = 1.0f) {
    for (int i = 0; i < 3; ++i) {
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        preset->m_least_pause = least_pause, preset->m_most_pause = most_pause;
        preset->m_again_after = again_after;
        preset->m_looks_to_target = looks_to_target;
        preset->m_near = preset->m_medium = preset->m_far = chance;
        attack.add_preset(std::move(preset));
    }
}

float drawn() { return canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f); }
float drawn(float least, float most) { return canonical(least + canonical(drawn() * canonical(most - least))); }

CEnemyMovement* movement_of(const CEntity& own) { return dynamic_cast<CEnemyMovement*>(own.way(Way::kEnemyMovement)); }
CFXComponent* effects_of(const CEntity& own) { return dynamic_cast<CFXComponent*>(own.way(Way::kFX)); }

// How much of the lightning is seen there.
void show_on_shell(DrawnModel& model, const StringId& material, float alpha) {
    float color[4] = {1, 1, 1, 1};
    model.mix_color(material, 0, color);
    color[3] = alpha;
    model.set_mix_color(material, 0, color);
}

}  // namespace

void CCharClassGammaAIComponent::add_attacks() {
    using Flying = CCharClassAttack::Flying;
    m_ram.m_name = StringId("AERIALRAMMING");
    m_ram.m_action = StringId("attackaerialramminginit");
    m_ram.m_turn = StringId("attackaerialrammingturn"), m_ram.m_end = StringId("attackaerialrammingend"), m_ram.m_impact = StringId("attackaerialrammingimpact");
    m_ram.m_flying = Flying::kOnly;
    m_ram.m_on_screen_for = 0.01f;
    m_ram.m_least_above = 0, m_ram.m_most_above = 1000.0f, m_ram.m_least_aside = 200.0f, m_ram.m_most_aside = 1200.0f;
    m_ram.m_speed = m_ram_speed, m_ram.m_speeds_up = m_ram_speeds_up;
    m_ram.m_brakes_for = 0.6f, m_ram.m_glides = 0.2f, m_ram.m_glides_for = 2.0f;
    m_ram.m_ends_after = m_ram_crazy_for, m_ram.m_ends_after_impact = m_ram_crazy_of_wall_for;
    m_ram.m_ground_within = 375.0f, m_ram.m_bounce = {0, 125.0f, 0};
    m_ram.m_shake = StringId("GAMMA_WALL_COLLISON");
    add_presets_to(m_ram, m_least_pause_flying, m_most_pause_flying, 0, false);

    m_sting.m_name = StringId("STING");
    m_sting.m_action = StringId("attackstinginit"), m_sting.m_longer = StringId("attackstinginitlonger"), m_sting.m_shorter = StringId("attackstinginitshorter");
    m_sting.m_minds_ice = false;
    m_unblockable_sting.m_name = StringId("STINGUNBLOCKABLE");
    m_unblockable_sting.m_action = StringId("attackstingunblockeableinit");
    m_unblockable_sting.m_frozen = false;
    for (CCharClassGammaAttack* const each : {static_cast<CCharClassGammaAttack*>(&m_sting), static_cast<CCharClassGammaAttack*>(&m_unblockable_sting)}) {
        each->m_flying = Flying::kNot;
        each->m_on_screen_for = 0.01f;
        each->m_reaches_target = each->m_target_on_floor = true;
        each->m_most_distance = 320.0f;
        add_presets_to(*each, m_least_pause, m_most_pause, 0, true);
    }

    m_discharge_air.m_name = StringId("DISCHARGEAIR");
    m_discharge_air.m_action = StringId("attackdischargeair");
    m_discharge_air.m_flying = Flying::kOnly;
    m_discharge_air.m_on_screen_for = 0.01f;
    m_discharge_air.m_target_on_floor = true, m_discharge_air.m_frozen = false;
    add_presets_to(m_discharge_air, m_least_pause_flying, m_most_pause_flying, 4.0f, true);
    // The original sets two numbers of the one before again here, which must have been meant for this one, and gives it the pauses of the ground.
    m_aimed_discharge_air.m_name = StringId("D_AIR_TARGETED");
    m_aimed_discharge_air.m_action = StringId("attackdischargetargetedair");
    m_aimed_discharge_air.m_flying = Flying::kOnly;
    m_aimed_discharge_air.m_frozen = false;
    add_presets_to(m_aimed_discharge_air, m_least_pause, m_most_pause, 0, true);

    m_discharge.m_name = StringId("DISCHARGE");
    m_discharge.m_action = StringId("attackdischargeinit"), m_discharge.m_end = StringId("attackdischargeend");
    m_discharge.m_flying = Flying::kNot;
    m_discharge.m_on_screen_for = 0.01f;
    m_discharge.m_reaches_target = true, m_discharge.m_frozen = false;
    m_discharge.m_lasts = m_discharges_for;
    m_discharge.m_most_distance = 780.0f;
    add_presets_to(m_discharge, m_least_pause, m_most_pause, 0, true);
    m_aimed_discharge.m_name = StringId("DISCHARGETARGETED");
    m_aimed_discharge.m_action = StringId("attackdischargetargetedinit"), m_aimed_discharge.m_end = StringId("attackdischargetargetedend");
    m_aimed_discharge.m_flying = Flying::kNot;
    m_aimed_discharge.m_on_screen = m_aimed_discharge.m_frozen = false;
    m_aimed_discharge.m_lasts = m_discharges_for;
    m_aimed_discharge.m_least_hanging = 800.0f;
    add_presets_to(m_aimed_discharge, m_least_pause, m_most_pause, 0, true);

    m_electrify.m_name = StringId("ELECTRIFY");
    m_electrify.m_action = StringId("attackelectrifyinit"), m_electrify.m_end = StringId("attackelectrifyend");
    m_electrify.m_flying = Flying::kNot;
    m_electrify.m_on_screen_for = 0.01f;
    m_electrify.m_left_out = 3;
    m_electrify.m_lasts = m_electrifies_for, m_electrify.m_not_before = 4.0f;
    m_electrify.m_scale = 1.0f;
    if (m_is_evolved) m_electrify.m_color = {1.0f, 0.3f, 0};
    add_presets_to(m_electrify, m_least_pause, m_most_pause, 3.0f, false);

    m_pulse_attack.m_name = StringId("PULSE");
    m_pulse_attack.m_action = StringId("attackelectricpulse");
    m_pulse_attack.m_flying = Flying::kNot;
    m_pulse_attack.m_on_screen = false;
    m_pulse_attack.m_looks_to_target = true;
    add_presets_to(m_pulse_attack, m_least_pause, m_most_pause, 3.0f, false, 0.5f);
    m_pulse_air.m_name = StringId("PULSEAIR");
    m_pulse_air.m_action = StringId("attackelectricpulseair");
    m_pulse_air.m_flying = Flying::kOnly;
    m_pulse_air.m_after_begin = 4.0f;
    add_presets_to(m_pulse_air, m_least_pause_flying, m_most_pause_flying, 3.0f, true);
    for (CCharClassGammaElectricPulseAttack* const each : {&m_pulse_attack, &m_pulse_air}) {
        each->m_on_screen_for = 0.01f;
        each->m_waits = 0, each->m_reach = 800.0f, each->m_goes_out_for = 0.5f;
    }

    m_mines_attack.m_name = StringId("MINES");
    m_mines_attack.m_action = StringId("attackelectricmines");
    m_mines_attack.m_flying = Flying::kOnly;
    m_mines_attack.m_on_screen_for = 0.01f;
    m_mines_attack.m_after_begin = 5.0f;
    m_mines_attack.m_lasts = 6.0f, m_mines_attack.m_pause_chance = 1.0f, m_mines_attack.m_again_after = 10.0f, m_mines_attack.m_again_if_pushed = 3.0f;
    m_mines_attack.m_how_much = 0.75f;
    add_presets_to(m_mines_attack, m_least_pause_flying, m_most_pause_flying, 0, false);

    m_giant_mine.m_name = StringId("GIANTMINE");
    m_giant_mine.m_action = StringId("attackgiantelectricmine");
    m_giant_mine.m_flying = Flying::kOnly;
    m_giant_mine.m_on_screen_for = 0.01f;
    m_giant_mine.m_reaches_target = false;
    m_giant_mine.m_mine = StringId("gammagiantelectricmine");
    m_giant_mine.m_mine_offset = {0, -80.0f, 0};
    add_presets_to(m_giant_mine, m_least_pause_flying, m_most_pause_flying, 0.5f, false);

    m_climb_attack.m_name = StringId("CLIMB");
    m_climb_attack.m_action = StringId("attackclimb");
    m_climb_attack.m_flying = Flying::kNot;
    m_climb_attack.m_on_screen_for = 0.01f;
    m_climb_attack.m_frozen = false;
    add_presets_to(m_climb_attack, m_least_pause, m_most_pause, 0.5f, true);

    m_landing.m_name = StringId("LANDING");
    m_landing.m_action = StringId("attacklandinginit");
    m_landing.m_flying = Flying::kOnly;
    m_landing.m_on_screen = m_landing.m_frozen = m_landing.m_not_before_landing = false;
    add_presets_to(m_landing, 0, 0, 0, false);

    m_takeoff.m_name = StringId("TAKEOFF");
    m_takeoff.m_action = StringId("attacktakeoff");
    m_takeoff.m_flying = Flying::kNot;
    m_takeoff.m_on_screen = m_takeoff.m_frozen = m_takeoff.m_not_before_takeoff = false;
    add_presets_to(m_takeoff, 0, 0, 0, false);
}

static bool flies(const CEntity& own) {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    return moves && moves->is_flying();
}

const DeathCameras& CCharClassGammaAIComponent::death_cameras(const CEntity& own) const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    return moves && (moves->in_air || moves->is_flying()) ? m_air_death_cameras : m_death_cameras;
}

StringId CCharClassGammaAIComponent::turn_action(const CEntity& own) const {
    if (flies(own)) return StringId("");
    const CEntity* const target = target_of(own);    // FIX (A): the original reads through null without one
    auto* const has = target ? dynamic_cast<CInventoryComponent*>(target->way(Way::kInventory)) : nullptr;
    const bool jumps_high = has && has->whole_amount(StringId("ITEM_HIGH_JUMP_BOOTS")) > 0;
    const auto* const ai = dynamic_cast<const CGammaAIComponent*>(own.way(Way::kAI));
    if (ai && ai->m_is_frozen) return StringId(jumps_high ? "frozenturn180" : "frozenturn180back");
    return StringId(jumps_high ? "turn180" : "turn180back");
}

void CGammaAIComponent::declare(Declare<CGammaAIComponent>& d) {
    using C = CGammaAIComponent;
    d.field<&C::m_lair_tile>("m_vInLairTilePos", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_lair_callback>("m_sInLairCallback", "");
    d.function<&C::add_valve>("AddValve");
    d.property<&C::arena_life, &C::set_arena_life>("m_fArenaLife", -1.0f);
}

void CGammaAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBaseAlphaAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassGammaAIComponent*>(its);
    const auto add = [this](CAttack& attack, const CCharClassAttack* of) { m_attacks.append(&attack), attack.take_settings(of); };
    add(m_ram, own ? &own->m_ram : nullptr);
    add(m_discharge_air, own ? &own->m_discharge_air : nullptr);
    add(m_aimed_discharge_air, own ? &own->m_aimed_discharge_air : nullptr);
    add(m_sting, own ? &own->m_sting : nullptr);
    add(m_unblockable_sting, own ? &own->m_unblockable_sting : nullptr);
    add(m_discharge, own ? &own->m_discharge : nullptr);
    add(m_aimed_discharge, own ? &own->m_aimed_discharge : nullptr);
    add(m_electrify, own ? &own->m_electrify : nullptr);
    add(m_pulse, own ? &own->m_pulse_attack : nullptr);
    add(m_pulse_air, own ? &own->m_pulse_air : nullptr);
    add(m_mines_attack, own ? &own->m_mines_attack : nullptr);
    add(m_giant_mine_attack, own ? &own->m_giant_mine : nullptr);
    add(m_climb_attack, own ? &own->m_climb_attack : nullptr);
    add(m_landing, own ? &own->m_landing : nullptr);
    add(m_takeoff, own ? &own->m_takeoff : nullptr);
}

void CGammaAIComponent::color_by_ice(bool on) {
    static const float kColor[4] = {0.4f, 0.6f, 1.0f, 0.05f};   // 0x00785848
    if (DrawnModel* const model = drawn_model()) model->set_mix_color(kIceMaterial, 2, on ? kColor : m_own_color);
}

void CGammaAIComponent::renew() {
    CBaseAlphaAIComponent::renew();
    if (CFXComponent* const effects = effects_of(*entity))
        for (const char* const each : kIce) effects->enable(StringId(each), false, false);
    color_by_ice(false);
    m_frozen_left = m_thaws_in = m_frozen_damage = 0;
    m_is_frozen = m_begins_to_thaw = m_thaws_on_ground = false;
    m_wants_to_land = m_wants_to_take_off = m_wants_to_flee = m_wants_a_valve = false;
    m_valve_reason = ValveReason::kNone;
    m_no_valve_for = 0;
    m_valve = {};
    m_valves.clear();
    m_is_in_valve = false;
    m_landing_in = m_takeoff_in = m_takeoff_at_last_in = m_flight_in = -1.0f;
    m_was_climbing = m_sees_target = m_target_over_floor = false;
    m_sees_for = m_sees_not_for = m_target_over_for = m_target_not_over_for = m_same_floor_for = 0;
    m_core_is_protected = m_protects_core = false;
    m_own_floor = m_her_floor = -1;
    m_core_protected_for = 0;
    movement_changed();
    m_stagger_damage = 0;
    m_since_stagger = -1.0f;
    m_thrown_for = 0;
    m_ground.m_collider = {};
    m_shell_seen_for = m_no_sparks_for = 0;
    m_since_cry = m_cries_at = -1.0f;
    m_lair_tile = {0, 0, 0};
    m_lair_callback = StringId("");
    m_arena_life = -1.0f;
    m_last_sting = StringId("");
}

void CGammaAIComponent::turned_off() {
    CBaseAlphaAIComponent::turned_off();
    CFXComponent* const effects = effects_of(*entity);
    if (m_protects_core || m_core_protected_for > 0) {
        m_core_protected_for = 0;
        m_protects_core = false;
        if (effects) effects->activate(kCoreProtected, false, false), effects->enable(kCoreProtected, false, false);
    }
    if (std::exchange(m_mouth_tag, nullptr) && effects)
        for (const char* const each : kFangs) effects->enable(StringId(each), false, false);
    if (!std::exchange(m_shell_tag, nullptr)) return;
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    for (const char* const each : kShell) show_on_shell(*drawn, StringId(each), 0);
    model->show_part(StringId(kShellPart), true);    // the original doesn't hide it, but nothing of it is seen
    m_shell_seen_for = 0;
}

void CGammaAIComponent::put_away() {
    CBaseAlphaAIComponent::put_away();
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->stop_listening(*this);
}

// What it did in the air doesn't count on the ground, nor the other way round.
void CGammaAIComponent::movement_changed() {
    m_stagger_damage = 0;
    m_speed = HitSpeed();
    m_ground_attacks = m_air_attacks = 0;
    m_climb = Climb::kNothing;
}

// Its shell is shut and without lightning.
void CGammaAIComponent::begin_play() {
    CBaseAlphaAIComponent::begin_play();
    if (CAnimationComponent* const animation = animation_of(*entity)) animation->listen(*this);
    if (*arena() && g_game) {
        m_ignores_time = false;
        g_game->m_board.get(section_of_level(), of_arena(arena(), "_IgnoreTargetLife"), &m_ignores_time);
    }
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    drawn->mix_color(kIceMaterial, 2, m_own_color);
    for (const char* const each : kShell) show_on_shell(*drawn, StringId(each), 0);
    model->show_part(StringId("C01_ClosedHead_Ch"), false);
    model->show_part(StringId(kShellPart), false);
}

bool CGammaAIComponent::goes_by_motion_speed() const { return flies(*entity); }

const Touch* CGammaAIComponent::ground_touch() const { return flies(*entity) ? &m_ground : CBaseAlphaAIComponent::ground_touch(); }

// Only its core and its mouth can be hurt, and there beams do nothing without ice, a missile or a boost of Samus's in them.
// As one hurts it in the air it may dodge, if it is an Evolved one.
HitResult CGammaAIComponent::met_hit(Hit& hit) {
    const HitResult answer = answer_to(hit);
    if (answer != HitResult::kNothing || !entity->way(Way::kMovement) || !flies(*entity)) return answer;
    const float times = settings().m_hit_speed, seconds = settings().m_hit_speed_for;
    if (may_dodge(m_speed, settings().m_hit_speed_chance, times, seconds) && start_its("airdodge", "Gamma Tweak Dodge Action", 0)) m_speed.begins(times, seconds);
    return answer;
}

HitResult CGammaAIComponent::answer_to(Hit& hit) {
    static const StringId kCore("core"), kMouth("mouth"), kNeck("neck"), kChin("chin"), kBack("back");
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const StringId part = colliders && hit.m_touched ? colliders->kind_of(*hit.m_touched) : StringId("");
    const bool in_core = part == kCore, in_mouth = part == kMouth || part == kNeck || part == kChin;
    const CGrabComponent* const holds = grab_of(*entity);
    const MetroidFactors& all = settings().m_is_evolved ? static_cast<const MetroidFactors&>(CTunableCharClassGammaEvolvedAIComponent::s_tunable) : CTunableCharClassGammaAIComponent::s_tunable;
    if (in_core || in_mouth || (hit.m_touched && colliders && holds && holds->is_in_grab())) hit.m_damage = canonical(hit.m_damage * factor(all, hit, in_mouth));
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Gamma Ignore Damage")) return HitResult::kCannotBeHurt;
    const bool kept_off = in_core ? m_core_is_protected && !(hit.m_kinds & kWeaponBoost) : in_mouth ? action_has(*entity, "Gamma FX Mouth") : m_shell_tag && part == kBack;
    if (kept_off && show_kept_off(hit, settings().m_plasma_effect, settings().m_missile_plasma_effect, !(m_no_sparks_for > 0))) m_no_sparks_for = 0.3f;
    if (kept_off || (!in_core && !in_mouth)) return HitResult::kCannotBeHurt;
    if (const HitResult answer = CBaseAlphaAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_kinds & kSuperMissile) {
        if (m_thrown_for <= 0 && !action_has(*entity, "Gamma Ignore Super Missile Reaction") && holds && !holds->is_in_grab() && entity->way(Way::kMovement) && flies(*entity)) thrown_by_super_missile(hit);
        return HitResult::kNothing;
    }
    if (hit.m_kinds & kSpinAttack) return HitResult::kHurt;
    if (hit.m_kinds & kBomb) {
        if (!in_core || !action_has(*entity, "Gamma Bomb Vulnerable") || !start_action(*entity, "bombimpact")) return HitResult::kCannotBeHurt;
        if (CEnemyMovement* const moves = movement_of(*entity)) moves->go_over_to(CEnemyMovement::State::kFlying);
        thaw(true);
        return HitResult::kHurt;
    }
    return hit.m_kinds & (kIceBeam | kMissile | kWeaponBoost) ? HitResult::kNothing : HitResult::kCannotBeHurt;
}

// The first time at once, then after 4 to 8 seconds.
void CGammaAIComponent::cry_in_lair(float delta) {
    m_since_cry = canonical(m_since_cry + delta);
    if (!(m_cries_at <= m_since_cry)) return;
    m_since_cry = 0;
    m_cries_at = canonical(4.0f + canonical(drawn() * 4.0f));
    call_script("PlayInLairScream");
}

void CGammaAIComponent::block_was_uncovered(const Block& block) {
    constexpr float kNear = 0.1f;
    const auto is_at = [](float wanted, float at) { return canonical(wanted - kNear) <= at && at <= canonical(wanted + kNear); };
    if (m_lair_callback.empty() || !is_at(m_lair_tile.x, block.m_at.x) || !is_at(m_lair_tile.y, block.m_at.y)) return;
    is_found();
    script::call(m_lair_callback.c_str());
}

// Only in the air. With room along its path it is faster for a time too, and what it does looks otherwise.
void CGammaAIComponent::thrown_by_super_missile(const Hit& hit) {
    const float seconds = settings().m_hit_speed_for, thrown_for = canonical(seconds + kThrownFor);
    const bool has_room = has_room_ahead(settings().m_hit_speed, seconds);
    if (!start_action(*entity, has_room ? "airstagger" : "airstaggercorner", 1)) return;
    throw_by(hit, settings().m_stagger);
    if (has_room) m_speed.begins(settings().m_hit_speed, thrown_for);
    else m_thrown_for = thrown_for;
}

bool CGammaAIComponent::may_be_held_by(const Hit& hit) const { return hit.m_touched && dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision)); }

void CGammaAIComponent::died(const Hit& hit) {
    CBaseAlphaAIComponent::died(hit);
    if (m_is_frozen) thaw(true);
    throw_away(hit, settings().m_death_impulse);
    CFXComponent* const effects = effects_of(*entity);
    if (!effects) return;
    for (const char* const each : kLightning) effects->enable(StringId(each), false, false);
    effects->enable(StringId("chargelightning"), false, false);
    effects->activate(StringId("chargelightning"), false, false);
}

void CGammaAIComponent::step(float delta) {
    constexpr float kDown = 2000.0f;                 // 0x00313E40
    if (action_has(*entity, "Gamma In Lair")) cry_in_lair(delta);
    step_mouth();
    step_shell(delta);
    if (m_thrown_for > 0) m_thrown_for = std::max(canonical(m_thrown_for - delta), 0.0f);
    if (m_since_stagger >= 0) m_since_stagger = canonical(m_since_stagger + delta);
    if (m_no_sparks_for >= 0) m_no_sparks_for = canonical(m_no_sparks_for - delta);
    if (flies(*entity)) find_ground(m_ground, kDown);
    step_speed(delta);
    const bool climbs = action_has(*entity, "Climbing");
    if (m_was_climbing && !climbs) find_path_along_ground();
    m_was_climbing = climbs;
    step_sight(delta);
    step_wants_valve(delta);
    if (flies(*entity)) {
        step_until_landing(delta);
    } else {
        m_wants_to_land = false;
        m_landing_in = -1.0f;
        if (m_is_frozen) step_until_flight(delta);
        else step_until_takeoff(delta);
    }
    const bool was_touched = m8C0;
    CBaseAlphaAIComponent::step(delta);
    step_ice(delta, was_touched);
    protect_core(delta);
}

void CGammaAIComponent::step_mouth() {
    CFXComponent* const effects = effects_of(*entity);
    if (!effects || !entity->way(Way::kAnimation)) return;
    const ActionCall::Span* const now = action_tag(*entity, "Gamma FX Mouth");
    if (now == m_mouth_tag) return;
    for (const char* const each : kFangs) {
        const StringId name(each);
        if (now) {
            effects->enable(name, true, false), effects->activate(name, true, false);
        } else if (HeldEffect* const its = effects->effect(name); its && its->m_object.particles()) {
            effects->activate(name, false, false), its->m_object.end_after_last();
        }
    }
    if (!m_mouth_tag || !now) call_script(now ? "OnFXMouthStart" : "OnFXMouthEnd");
    m_mouth_tag = now;
}

void CGammaAIComponent::step_shell(float delta) {
    constexpr float kHardly = 0.001f, kSlowly = 0.5f;
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn || !entity->way(Way::kAnimation)) return;
    if (const ActionCall::Span* const now = action_tag(*entity, "Gamma FX Shell"); now != m_shell_tag) {
        if (now) model->show_part(StringId(kShellPart), true);
        m_shell_seen_for = 0;
        for (const char* const each : kShell) {
            const StringId material(each);
            float color[4] = {1, 1, 1, 1};
            drawn->mix_color(material, 0, color);
            const float off = now ? canonical(1.0f - color[3]) : color[3];
            color[3] = now ? 1.0f : 0.0f;
            if (canonical(off - kHardly) > 0 || canonical(off + kHardly) < 0) drawn->change_mix_color(material, 0, color, canonical(off * kSlowly));
            else drawn->set_mix_color(material, 0, color);
            if (!now) m_shell_seen_for = each == kShell[0] ? off : std::max(off, m_shell_seen_for);
        }
        if (!m_shell_tag || !now) call_script(now ? "OnFXShellStart" : "OnFXShellEnd");
        m_shell_tag = now;
    }
    if (!(0 < m_shell_seen_for)) return;
    m_shell_seen_for = canonical(m_shell_seen_for - delta);
    if (m_shell_seen_for > 0) return;
    m_shell_seen_for = 0;
    model->show_part(StringId(kShellPart), false);
}

void CGammaAIComponent::happened(int16_t kind, NamedValues* arguments) {
    static const StringId kTime("Time");
    CBaseAlphaAIComponent::happened(kind, arguments);
    if (float seconds = 0; kind == 27 && arguments && arguments->get_number(kTime, &seconds)) m_core_protected_for = m_core_protected_for >= seconds ? m_core_protected_for : seconds;
}

void CGammaAIComponent::step_speed(float delta) { m_speed.step(delta, settings().m_hit_speed_for, settings().m_hit_speed_curve.c_str()); }

void CGammaAIComponent::step_sight(float delta) {
    const auto count = [delta](bool is, float& so, float& not_so) {
        float& on = is ? so : not_so;
        on = canonical(on + delta);
        (is ? not_so : so) = 0;
    };
    m_sees_target = sees(Sight::kPosition);
    count(m_sees_target, m_sees_for, m_sees_not_for);

    const CSpawnPointComponent* const point = entity->way(Way::kLife) ? point_of(*entity) : nullptr;
    const CEntity* const group = point ? point->m_group.get() : nullptr;
    const NavFloors* const its = group && g_nav_mesh ? g_nav_mesh->floors(group->name) : nullptr;
    const CEntity* const target = target_of(*entity);
    m_own_floor = m_her_floor = -1;
    if (its && target) {
        const Vector3 here = entity->place.place(), there = target->place.place();
        const auto is_over = [](const Vector3& who, const NavFloors::Floor& floor) { return floor.m_from.y < who.y && floor.m_from.x <= who.x && who.x <= floor.m_to.x; };
        for (uint32_t i = 0; i < its->m_floors.size() && (m_own_floor < 0 || m_her_floor < 0); ++i) {
            if (is_over(here, its->m_floors.begin()[i])) m_own_floor = int32_t(i);
            if (is_over(there, its->m_floors.begin()[i])) m_her_floor = int32_t(i);
        }
    }
    m_target_over_floor = m_her_floor >= 0;
    count(m_target_over_floor, m_target_over_for, m_target_not_over_for);
    m_same_floor_for = m_target_over_floor && m_own_floor == m_her_floor ? canonical(m_same_floor_for + delta) : 0;
}

void CGammaAIComponent::step_until_landing(float delta) {
    m_wants_to_take_off = m_wants_to_flee = false;
    m_takeoff_in = m_takeoff_at_last_in = m_flight_in = -1.0f;
    if (m_wants_to_land) return;
    if (m_valve_reason != ValveReason::kNone) {      // it goes there on the ground
        m_wants_to_land = true;
        return;
    }
    if (m_landing_in < 0) {
        m_landing_in = drawn(settings().m_least_until_landing, settings().m_most_until_landing);
    } else if (m_landing_in > 0) {
        m_landing_in = canonical(m_landing_in - delta);
        if (m_landing_in <= 0) m_landing_in = 0, m_wants_to_land = true;
    }
}

// Once the first time is over it does if it has attacked there, and else after another.
void CGammaAIComponent::step_until_takeoff(float delta) {
    m_wants_to_flee = false;
    m_flight_in = -1.0f;
    if (m_valve_reason != ValveReason::kNone) {
        m_wants_to_take_off = false;
        m_takeoff_in = m_takeoff_at_last_in = -1.0f;
        return;
    }
    if (m_wants_to_take_off) return;
    if (m_takeoff_in < 0) {
        m_takeoff_in = drawn(settings().m_least_until_takeoff, settings().m_most_until_takeoff);
    } else if (m_takeoff_in > 0) {
        m_takeoff_in = canonical(m_takeoff_in - delta);
        if (m_takeoff_in > 0) return;
        if (m_ground_attacks > 0) m_wants_to_take_off = true;
        else m_takeoff_in = 0;
    } else if (m_ground_attacks > 0) {
        m_wants_to_take_off = true;
    } else if (m_takeoff_at_last_in < 0) {
        m_takeoff_at_last_in = drawn(settings().m_least_more_until_takeoff, settings().m_most_more_until_takeoff);
    } else if (m_takeoff_at_last_in > 0) {
        m_takeoff_at_last_in = canonical(m_takeoff_at_last_in - delta);
        if (m_takeoff_at_last_in <= 0) m_takeoff_at_last_in = 0, m_wants_to_take_off = true;
    }
}

// She is near and can't get at it, or stands with it on one floor out of its reach; it lost too much life; or its time is over.
void CGammaAIComponent::step_until_flight(float delta) {
    constexpr float kLong = 2.0f, kNear = 500.0f, kThawsIn = 0.1f;
    m_wants_to_take_off = false;
    m_takeoff_in = m_takeoff_at_last_in = -1.0f;
    if (m_wants_to_flee || m_begins_to_thaw) return;
    const CEntity* const target = target_of(*entity);
    const auto* const moves = target ? dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement)) : nullptr;
    const bool stands_there = whole(m_same_floor_for) > whole(kLong) && moves && !moves->in_air && whole(m_unreached_for) > whole(kLong);
    const bool is_near = whole(m_target_not_over_for) > whole(kLong) && target && std::fabs(canonical(target->place.place().x - entity->place.place().x)) < kNear;
    if (!stands_there && !is_near && !(m_frozen_damage >= settings().m_flees_of_damage)) {
        if (m_flight_in < 0) {
            m_flight_in = drawn(settings().m_least_until_flight, settings().m_most_until_flight);
            return;
        }
        if (m_flight_in > 0) {
            m_flight_in = canonical(m_flight_in - delta);
            if (m_flight_in > 0) return;
            if (m_ground_attacks < 1) m_flight_in = 0;
        }
        if (m_ground_attacks < 1) return;
    }
    if (settings().m_thaws_at_once_chance <= drawn()) m_wants_to_flee = true;
    else thaw_in(kThawsIn, true);
}

void CGammaAIComponent::thaw_in(float seconds, bool on_ground) {
    if (!m_is_frozen || !(m_thaws_in <= 0)) return;
    m_begins_to_thaw = true;
    m_thaws_in = seconds;
    m_thaws_on_ground = on_ground;
}

// On its way to a valve it stays frozen, and it doesn't fly off while it wants to one.
void CGammaAIComponent::step_ice(float delta, bool was_touched) {
    if (m_begins_to_thaw) {
        if (m_is_frozen && !was_touched && start_action(*entity, "unfreezefailini")) m_begins_to_thaw = false;
        return;
    }
    if (m_frozen_left > 0 && m_thaws_in <= 0) {
        if (m_valve) return;
        m_frozen_left = canonical(m_frozen_left - delta);
        if (m_frozen_left > 0) {
            const CEntity* const target = target_of(*entity);
            const auto* const samus = target ? dynamic_cast<const CSamusMovement*>(target->way(Way::kSamusMovement)) : nullptr;
            if (!samus || !action_has(*target, "Grapple") || samus->grapple_seconds <= settings().m_frozen_unreached_for) return;
        }
        m_frozen_left = 0;
        thaw_in(settings().m_thaws_for, false);
        return;
    }
    if (!(m_thaws_in > 0) || is_dead(entity)) return;
    m_thaws_in = canonical(m_thaws_in - delta);
    if (m_thaws_in > 0) return;
    m_thaws_in = 0;
    const bool flies_off = drawn() >= settings().m_thaws_on_ground_chance && !m_thaws_on_ground && m_valve_reason == ValveReason::kNone;
    start_action(*entity, flies_off ? "unfreeze" : "unfreezefloor");
    thaw(flies_off);
}

void CGammaAIComponent::freeze() {
    static const uint32_t kMaintain = name_hash("Maintain Frame");
    constexpr float kQuarter = std::numbers::pi_v<float> / 2;
    if (!m_is_frozen) m_frozen_damage = 0;
    m_stagger_damage = 0;
    if (!m_is_frozen) call_script("OnFrozenStart");
    m_frozen_left = settings().m_frozen_for;
    m_is_frozen = true;
    CFXComponent* const effects = effects_of(*entity);
    if (effects) effects->enable(StringId("iceparticles"), true, true), effects->enable(StringId("icemodelcomplete"), true, false), effects->enable(StringId("icemodel"), false, false);
    color_by_ice(true);

    CEnemyMovement* const moves = movement_of(*entity);
    if ((!moves || moves->state == CEnemyMovement::State::kWalking) && !action_has(*entity, "Landing")) {
        StringId name;
        if (const ActionCall::Span* const tweak = action_tag(*entity, "Gamma Tweak Frozen Action"); tweak && tweak->arguments && names_action(*tweak->arguments, &name)) {
            bool keeps = false;
            tweak->arguments->get(kMaintain, &keeps);
            start_action(*entity, name.c_str(), keeps ? 6 : 2);
        }
    } else {
        start_action(*entity, "fallinit", 1);
        if (moves) moves->go_over_to(CEnemyMovement::State::kWalking);
        entity->place.take_angles({0, entity->place.angles().y > 0 ? kQuarter : -kQuarter, 0});
        entity->was_turned = true;
    }
    if (!effects) return;
    for (const char* const each : kLightning) effects->enable(StringId(each), false, false);
    effects->enable(StringId("chargelightning"), false, false);
    effects->activate(StringId("chargelightning"), false, false);
}

void CGammaAIComponent::thaw(bool takes_off) {
    m_frozen_damage = 0;
    if (m_is_frozen) {
        call_script("OnFrozenEnd");
        fly_off_in_pieces(*entity, StringId("ice_casquery"), 5, {-1200, -100, -100}, {1200, 1200, 3000});
        if (takes_off) m_protects_core = true;
        else m_core_protected_for = std::max(m_core_protected_for, settings().m_core_protected_on_ground);
    }
    m_wants_to_take_off = false;
    m_takeoff_in = m_takeoff_at_last_in = -1.0f;
    m_frozen_left = m_thaws_in = 0;
    m_is_frozen = m_begins_to_thaw = m_thaws_on_ground = false;
    if (CEnemyMovement* const moves = movement_of(*entity); moves && takes_off) moves->go_over_to(CEnemyMovement::State::kFlying);
    if (CFXComponent* const effects = effects_of(*entity)) {
        for (const char* const each : kLightning) effects->enable(StringId(each), true, false);
        for (const char* const each : kIce) effects->enable(StringId(each), false, false);
    }
    color_by_ice(false);
}

// For a time, and once it is on its path in the air after its ice; then it may dodge at once, where its path goes on straight.
void CGammaAIComponent::protect_core(float delta) {
    CFXComponent* const effects = effects_of(*entity);
    bool is = false;
    if (!is_dead(entity) && effects) {
        if (m_core_protected_for > 0) m_core_protected_for = std::max(canonical(m_core_protected_for - delta), 0.0f);
        const CAINavigationComponent* const navigation = m_protects_core ? navigation_of(*entity) : nullptr;
        const auto* const follows = navigation ? dynamic_cast<const FollowingMode*>(navigation->mode()) : nullptr;
        const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
        if (follows && moves && entity->way(Way::kAnimation) && follows->m_at >= 0) {
            m_protects_core = false;
            m_core_protected_for = std::max(m_core_protected_for, settings().m_core_protected_flying);
            const float far = canonical(canonical(moves->CMovementComponent::motion_speed() * settings().m_hit_speed) * settings().m_hit_speed_for);
            if (!follows->turns_round_within(far) && start_action(*entity, "airdodge")) m_speed.begins(settings().m_hit_speed, settings().m_hit_speed_for);
        }
    }
    if (!is_dead(entity)) is = m_protects_core || m_core_protected_for != 0;
    if (is == m_core_is_protected) return;
    m_core_is_protected = is;
    if (!effects || (!is && !effects->effect(kCoreProtected))) return;
    if (is) effects->enable(kCoreProtected, true, false);
    effects->activate(kCoreProtected, is, !is);
}

void CGammaAIComponent::was_hurt(const Hit& hit) {
    static const StringId kCore("core");
    constexpr uint32_t kChargedIce = kIceBeam | kChargeBeam;
    CBaseAlphaAIComponent::was_hurt(hit);
    if (m_is_frozen) m_frozen_damage = canonical(m_frozen_damage + hit.m_damage);
    if (entity->way(Way::kLife) && !is_dead(entity) && !m_is_frozen && (hit.m_kinds & kChargedIce) == kChargedIce && !(hit.m_kinds & kSpinAttack)) {
        const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
        if (colliders && hit.m_touched && colliders->kind_of(*hit.m_touched) == kCore) freeze();
    }
    if (!(m_since_stagger < 0 || m_since_stagger >= settings().m_stagger_pause)) return;
    if (m_is_frozen || !entity->way(Way::kMovement) || flies(*entity) || !entity->way(Way::kAnimation) || action_has(*entity, "Stagger")) return;
    m_stagger_damage = canonical(m_stagger_damage + hit.m_damage);
    if (!(m_stagger_damage >= settings().m_stagger_damage) || !action_has(*entity, "Can Be Staggered")) return;
    if (start_action(*entity, "stagger")) m_stagger_damage = m_since_stagger = 0;
}

void CGammaAIComponent::hold_ends() {
    if (m_is_frozen) {
        m_wants_to_flee = true;
        thaw_in(settings().m_thaws_for_held, false);
        return;
    }
    m_wants_to_take_off = true;
    if (auto* const part = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAIAttack))) part->begin(-1.0f, &m_takeoff, 1, StringId(""), 0);
}

void CGammaAIComponent::attack_begun(const CAttack& attack) {
    CBaseAlphaAIComponent::attack_begun(attack);
    const CAnimationComponent* const animation = &attack == &m_sting ? animation_of(*entity) : nullptr;
    if (const Action* const plays = animation ? animation->action_in("FullBody") : nullptr) m_last_sting = StringId(plays->name.c_str());
}

void CGammaAIComponent::attack_ended(const CAttack* attack) {
    using State = CEnemyMovement::State;
    using Flying = CCharClassAttack::Flying;
    CBaseAlphaAIComponent::attack_ended(attack);
    const CEnemyMovement* const moves = movement_of(*entity);
    if (attack == &m_landing || attack == &m_takeoff || !moves || !attack || !attack->m_its) return;
    if (moves->state == State::kWalking && attack->m_its->m_flying == Flying::kNot) ++m_ground_attacks;
    if (moves->state == State::kFlying && attack->m_its->m_flying == Flying::kOnly) ++m_air_attacks;
}

void CGammaAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool) const {
    if (asked.m_may.size() > 1) {
        const auto has = [&asked](const CAttack& attack) { return std::find(asked.m_may.begin(), asked.m_may.end(), &attack) != asked.m_may.end(); };
        const CAttack* first = nullptr;
        for (const CAttack* const each : {static_cast<const CAttack*>(&m_landing), static_cast<const CAttack*>(&m_takeoff), static_cast<const CAttack*>(&m_aimed_discharge), static_cast<const CAttack*>(&m_aimed_discharge_air)})
            if (!first && has(*each)) first = each;
        if (first) asked.m_may.clear(), asked.m_may.append(const_cast<CAttack*>(first));
    }
    order_varied(asked, preset, 1, 4);
}

HitResult CGammaAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    static const StringId kDischarge("electricdischarge"), kAimed("electricdischargetargeted");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (colliders && hit.m_by_collider)
        if (const StringId& kind = colliders->kind_of(*hit.m_by_collider); kind == kDischarge || kind == kAimed) hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
