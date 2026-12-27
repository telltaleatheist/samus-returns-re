#include "game/world/gamma_ai.h"

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/declare.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/grab_component.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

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
    d.property<&C::m_hit_speed>("m_fImpactSpeedModifier", 2.0f);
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
    d.property<&C::m_arena_life>("m_fArenaLife", -1.0f);
}

void CGammaAIComponent::renew() {
    CBaseAlphaAIComponent::renew();
    m_is_frozen = m_wants_to_flee = m_wants_a_valve = m_core_is_protected = false;
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)))
        for (const char* const each : {"iceparticles", "icemodelcomplete", "icemodel"}) effects->enable(StringId(each), false, false);
    m_ground.m_collider = {};
    m_lair_tile = {0, 0, 0};
    m_lair_callback = StringId("");
    m_arena_life = -1.0f;
}

// Its shell is shut and without lightning.
void CGammaAIComponent::begin_play() {
    CBaseAlphaAIComponent::begin_play();
    auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    for (const char* const each : {"MP_FXMeshMtl00_00", "MP_FXMeshMtl00_01"}) {
        const StringId material(each);
        float color[4] = {1, 1, 1, 1};
        drawn->mix_color(material, 0, color);
        color[3] = 0;
        drawn->set_mix_color(material, 0, color);
    }
    model->show_part(StringId("C01_ClosedHead_Ch"), false);
    model->show_part(StringId("C01_Electricity_Ch"), false);
}

bool CGammaAIComponent::goes_by_motion_speed() const { return flies(*entity); }

const Touch* CGammaAIComponent::ground_touch() const { return flies(*entity) ? &m_ground : CBaseAlphaAIComponent::ground_touch(); }

// Only its core and its mouth can be hurt, and there beams do nothing without ice, a missile or a boost of Samus's in them.
HitResult CGammaAIComponent::met_hit(Hit& hit) {
    static const StringId kCore("core"), kMouth("mouth"), kNeck("neck"), kChin("chin");
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    const StringId part = colliders && hit.m_touched ? colliders->kind_of(*hit.m_touched) : StringId("");
    const bool in_core = part == kCore, in_mouth = part == kMouth || part == kNeck || part == kChin;
    const CGrabComponent* const holds = grab_of(*entity);
    const MetroidFactors& all = settings().m_is_evolved ? static_cast<const MetroidFactors&>(CTunableCharClassGammaEvolvedAIComponent::s_tunable) : CTunableCharClassGammaAIComponent::s_tunable;
    if (in_core || in_mouth || (hit.m_touched && colliders && holds && holds->is_in_grab())) hit.m_damage = canonical(hit.m_damage * factor(all, hit, in_mouth));
    if (!entity->way(Way::kAnimation) || action_has(*entity, "Gamma Ignore Damage")) return HitResult::kCannotBeHurt;
    if (in_core ? m_core_is_protected && !(hit.m_kinds & kWeaponBoost) : !in_mouth || action_has(*entity, "Gamma FX Mouth")) return HitResult::kCannotBeHurt;
    if (const HitResult answer = CBaseAlphaAIComponent::met_hit(hit); answer != HitResult::kNothing) return answer;
    if (hit.m_kinds & kSuperMissile) return HitResult::kNothing;
    if (hit.m_kinds & kSpinAttack) return HitResult::kHurt;
    if (hit.m_kinds & kBomb) return HitResult::kCannotBeHurt;
    return hit.m_kinds & (kIceBeam | kMissile | kWeaponBoost) ? HitResult::kNothing : HitResult::kCannotBeHurt;
}

void CGammaAIComponent::died(const Hit& hit) {
    CBaseAlphaAIComponent::died(hit);
    throw_away(hit, settings().m_death_impulse);
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;
    for (const char* const each : {"lightningcore", "outcorelightning", "chargelightning"}) effects->enable(StringId(each), false, false);
    effects->activate(StringId("chargelightning"), false, false);
}

void CGammaAIComponent::step(float delta) {
    constexpr float kDown = 2000.0f;                 // 0x00313E40
    if (flies(*entity)) find_ground(m_ground, kDown);
    CBaseAlphaAIComponent::step(delta);
}

HitResult CGammaAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    static const StringId kDischarge("electricdischarge"), kAimed("electricdischargetargeted");
    const auto* const colliders = dynamic_cast<const CCollisionComponent*>(entity->way(Way::kCollision));
    if (colliders && hit.m_by_collider)
        if (const StringId& kind = colliders->kind_of(*hit.m_by_collider); kind == kDischarge || kind == kAimed) hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
