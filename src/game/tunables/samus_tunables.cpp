#include "game/tunables/samus_tunables.h"

namespace msr::game {

constinit CClass CTunableAbilityComponent::s_class = a_tunable<CTunableAbilityComponent>("CTunableAbilityComponent");
CTunableAbilityComponent CTunableAbilityComponent::s_tunable;
// @ 0x00308798
void CTunableAbilityComponent::declare(Declare<CTunableAbilityComponent>& d) {
    using C = CTunableAbilityComponent;
    d.field<&C::synchronized_block_time>("m_fSynchronizedBlockTime", 0.34f);
    d.field<&C::energy_used_on_block>("m_fSpecialEnergyConsumedOnBlock", 0.0f);
    d.field<&C::shield_min_angle>("m_fShieldMinAngle", 0.43633232f);
    d.field<&C::shield_max_angle>("m_fShieldMaxAngle", 1.0471976f);
    d.field<&C::min_time_between_melee>("m_fMinTimeBetweenMeleeActions", 0.83f);
    d.field<&C::hold_to_start_deactivating_all>("m_fActivationHoldToStartDeactivateAll", 0.3f);
    d.field<&C::hold_to_complete_deactivating_all>("m_fActivationHoldToCompleteDeactivateAll", 1.3f);
}

constinit CClass CTunableAbilityPhaseDisplacement::s_class =
    a_tunable<CTunableAbilityPhaseDisplacement>("CTunableAbilityPhaseDisplacement");
CTunableAbilityPhaseDisplacement CTunableAbilityPhaseDisplacement::s_tunable;
// @ 0x003CBE18
void CTunableAbilityPhaseDisplacement::declare(Declare<CTunableAbilityPhaseDisplacement>& d) {
    using C = CTunableAbilityPhaseDisplacement;
    d.field<&C::energy_per_second>("fConsumptionPerSecond", 100.0f);
    d.field<&C::alpha_factor>("fAlphaFactor", 0.5f);
    d.field<&C::alpha_energy_per_second>("fAlphaConsumptionPerSecond", 250.0f);
    d.field<&C::gamma_factor>("fGammaFactor", 0.5f);
    d.field<&C::gamma_energy_per_second>("fGammaConsumptionPerSecond", 250.0f);
    d.field<&C::zeta_factor>("fZetaFactor", 0.5f);
    d.field<&C::zeta_energy_per_second>("fZetaConsumptionPerSecond", 250.0f);
    d.field<&C::omega_factor>("fOmegaFactor", 0.5f);
    d.field<&C::omega_energy_per_second>("fOmegaConsumptionPerSecond", 250.0f);
    d.field<&C::queen_factor>("fQueenFactor", 0.5f);
    d.field<&C::queen_energy_per_second>("fQueenConsumptionPerSecond", 250.0f);
    d.field<&C::ridley_factor>("fRidleyFactor", 0.5f);
    d.field<&C::ridley_energy_per_second>("fRidleyConsumptionPerSecond", 250.0f);
    d.field<&C::manic_miner_bot_factor>("fManicMinerBotFactor", 0.5f);
    d.field<&C::manic_miner_bot_energy_per_second>("fManicMinerBotConsumptionPerSecond", 250.0f);
}

constinit CClass CTunableAbilityScanningPulse::s_class =
    a_tunable<CTunableAbilityScanningPulse>("CTunableAbilityScanningPulse");
CTunableAbilityScanningPulse CTunableAbilityScanningPulse::s_tunable;
// @ 0x0038E6C0
void CTunableAbilityScanningPulse::declare(Declare<CTunableAbilityScanningPulse>& d) {
    using C = CTunableAbilityScanningPulse;
    d.field<&C::energy_on_activation>("m_fConsumptionOnActivation", 200.0f);
    d.field<&C::discovered_tiles_time>("m_fDiscoveredBreakableTilesTime", 7.0f);
    d.field<&C::discovered_tiles_distance>("m_fDiscoveredBreakableTilesDistance", 3000.0f);
    d.field<&C::discovered_tile_initial_color>("m_vDiscoveredBreakableTileInitialColor", {1.0f, 1.0f, 1.0f});
    d.field<&C::discovered_tile_initial_alpha>("m_fDiscoveredBreakableTileInitialAlpha", 0.0f);
    d.field<&C::discovered_tile_color>("m_vDiscoveredBreakableTileColor", {1.0f, 1.0f, 1.0f});
    d.field<&C::discovered_tile_alpha>("m_fDiscoveredBreakableTileAlpha", 0.7f);
    d.field<&C::discovered_tile_end_color>("m_vDiscoveredBreakableTileEndColor", {1.0f, 1.0f, 1.0f});
    d.field<&C::discovered_tile_end_alpha>("m_fDiscoveredBreakableTileEndAlpha", 0.0f);
    d.field<&C::charging_time>("m_fChargingTime", 1.5f);
    d.field<&C::charge_play_sound>("m_sChargePlaySound", "");
    d.field<&C::charge_cancel_sound>("m_sChargeCancelSound", "");
}

constinit CClass CTunableMorphBallMovement::s_class = a_tunable<CTunableMorphBallMovement>("CTunableMorphBallMovement");
CTunableMorphBallMovement CTunableMorphBallMovement::s_tunable;
// @ 0x00340BE4
void CTunableMorphBallMovement::declare(Declare<CTunableMorphBallMovement>& d) {
    using C = CTunableMorphBallMovement;
    d.field<&C::water_bomb_first_impact_factor>("fWaterBombFirstImpactFactor", 1.0f);
    d.field<&C::water_bomb_second_impact_factor>("fWaterBombSecondImpactFactor", 1.0f);
    d.field<&C::water_bomb_third_impact_factor>("fWaterBombThirdImpactFactor", 0.6f);
    d.field<&C::water_bomb_fourth_impact_factor>("fWaterBombFourthImpactFactor", 0.4f);
    d.field<&C::water_bomb_fifth_impact_factor>("fWaterBombFifthImpactFactor", 0.2f);
    d.field<&C::squared_distance_to_spider_jump_with_bomb>("fSqrDistanceToMakeSpiderJumpWithBomb", 625.0f);
}

constinit CClass CTunableCharacterMovement::s_class = a_tunable<CTunableCharacterMovement>("CTunableCharacterMovement");
CTunableCharacterMovement CTunableCharacterMovement::s_tunable;
// @ 0x0032B12C
void CTunableCharacterMovement::declare(Declare<CTunableCharacterMovement>& d) {
    using C = CTunableCharacterMovement;
    d.field<&C::fix_position_default_tolerance>("m_fFixPositionDefaultTolerance", 42.0f);
}

constinit CClass CTunablePlayerMovement::s_class = a_tunable<CTunablePlayerMovement>("CTunablePlayerMovement");
CTunablePlayerMovement CTunablePlayerMovement::s_tunable;
// @ 0x002DDD9C
void CTunablePlayerMovement::declare(Declare<CTunablePlayerMovement>& d) {
    using C = CTunablePlayerMovement;
    d.field<&C::slow_down_factor>("m_fSlowDownFactor", 0.6f);
    d.field<&C::slow_down_factor_morph_ball>("m_fSlowDownFactorMorphBall", 0.8f);
    d.field<&C::slow_down_impulse_factor>("m_fSlowDownImpulseFactor", 0.72f);
}

constinit CClass CTunableSamusGrappleMovementState::s_class =
    a_tunable<CTunableSamusGrappleMovementState>("CTunableSamusGrappleMovementState");
CTunableSamusGrappleMovementState CTunableSamusGrappleMovementState::s_tunable;
// @ 0x003F7724
void CTunableSamusGrappleMovementState::declare(Declare<CTunableSamusGrappleMovementState>& d) {
    using C = CTunableSamusGrappleMovementState;
    d.field<&C::init_hang_distance>("m_fGrappleInitHangDistance", 250.0f);
    d.field<&C::swing_short_distance>("m_fGrappleSwingShortDistance", 225.0f);
    d.field<&C::swing_long_distance>("m_fGrappleSwingLongDistance", 425.0f);
    d.field<&C::going_to_grapple_min_speed>("m_fGoingToGrappleMinSpeed", 50.0f);
    d.field<&C::going_to_grapple_max_speed>("m_fGoingToGrappleMaxSpeed", 2500.0f);
    d.field<&C::going_to_swing_accel>("m_fGoingToSwingGrappleAccel", 10000.0f);
    d.field<&C::going_to_swing_perpendicular_friction>("m_fGoingToSwingGrapplePerpendicularFriction", 4.0f);
    d.field<&C::going_to_hang_accel>("m_fGoingToHangGrappleAccel", 10000.0f);
    d.field<&C::going_to_hang_perpendicular_friction>("m_fGoingToHangGrapplePerpendicularFriction", -1.0f);
    d.field<&C::hang_arrive_desired_time>("m_fHangGoingToGrappleArriveDesiredTime", 0.01f);
    d.field<&C::swing_arrive_desired_time>("m_fSwingGoingToGrappleArriveDesiredTime", 0.08f);
    d.field<&C::swing_progressive_impulse_accel>("m_fSwingProgressiveImpulseAccel", 2300.0f);
    d.field<&C::swing_progressive_max_time>("m_fSwingProgressiveMaxTime", 0.5f);
    d.field<&C::swing_max_angle_cos>("m_fSwingMaxAngCos", 0.7f);
    d.field<&C::swing_short_perpendicular_friction>("m_fSwingShortPerpendicularFriction", 3.0f);
    d.field<&C::swing_long_perpendicular_friction>("m_fSwingLongPerpendicularFriction", 2.0f);
    d.field<&C::swing_long_perpendicular_friction_impulse>("m_fSwingLongPerpendicularFrictionInImpulse", 1.0f);
    d.field<&C::swing_long_perpendicular_friction_impulse_braking>("m_fSwingLongPerpendicularFrictionInImpulseBraking",
                                                                   1.5f);
    d.field<&C::swing_direction_max_speed>("m_fSwingGrappleDirMaxSpeed", 10000.0f);
    d.field<&C::swing_direction_accel>("m_fSwingGrappleDirAccel", 100000.0f);
    d.field<&C::swing_yaw_speed>("m_fSwingYawSpeed", 15.0f);
    d.field<&C::swing_input_desired_distance_time>("m_fSwingInputDesiredDistanceTime", 0.1f);
    d.field<&C::swing_play_animations>("m_bSwingPlayAnimations", true);
    d.field<&C::swing_impulse_preparation_time>("m_fSwingImpulsePreparationTime", 0.1f);
    d.field<&C::swing_keep_energy_max_accel>("m_fSwingKeepEnergyMaxAccel", 10000.0f);
    d.field<&C::swing_min_speed_to_keep_direction>("m_fSwingMinSpeedToKeepDirection", 3000.0f);
    d.field<&C::swing_exit_impulse_min_speed_x>("m_fSwingExitImpulseMinSpeedX", 600.0f);
    d.field<&C::swing_exit_impulse_max_speed_x>("m_fSwingExitImpulseMaxSpeedX", 800.0f);
    d.field<&C::swing_exit_impulse_min_velocity_y>("m_fSwingExitImpulseMinVelY", 800.0f);
    d.field<&C::to_grapple_perpendicular_friction_interp_speed>("m_fToGrapplePerpFrictionInterpSpeed", 10.0f);
    d.field<&C::to_grapple_target_distance_interp_speed>("m_fToGrappleTargetDistanceInterpSpeed", 1000.0f);
    d.field<&C::direction_max_speed_interp_speed>("m_fGrappleDirMaxSpeedInterpSpeed", 5000.0f);
    d.field<&C::gravity_multiplier>("m_fGravityMultiplier", 1.25f);
    d.field<&C::max_height_ratio_to_start_break_impulse>("m_fMaxHeightRatioToStartBreakImpulse", 0.7f);
}

constinit CClass CTunablePlayerLifeComponent::s_class =
    a_tunable<CTunablePlayerLifeComponent>("CTunablePlayerLifeComponent");
CTunablePlayerLifeComponent CTunablePlayerLifeComponent::s_tunable;
// @ 0x0038378C
void CTunablePlayerLifeComponent::declare(Declare<CTunablePlayerLifeComponent>& d) {
    using C = CTunablePlayerLifeComponent;
    d.field<&C::varia_suit_damage_factor>("m_fVariaSuitDamageMult", 0.75f);
    d.field<&C::gravity_suit_damage_factor>("m_fGravitySuitDamageMult", 0.5f);
    d.field<&C::fusion_damage_factor>("m_fFusionDamageMult", 2.0f);
    d.field<&C::hard_mode_damage_factor>("m_fHardModeDamageMult", 1.5f);
    d.field<&C::morph_impulse_default_damage>("m_fMorphImplulseDefaultDamage", 100.0f);
    d.field<&C::on_death_musics_fade>("m_fOnDeathMusicsFade", 0.0f);
    d.field<&C::slomo_interp_time_dead>("m_fSlomoInterpTimeDead", 0.0f);
    d.field<&C::slomo_interp_time_revive>("m_fSlomoInterpTimeRevive", 0.0f);
}

constinit CClass CTunableReserveTanks::s_class = a_tunable<CTunableReserveTanks>("CTunableReserveTanks");
CTunableReserveTanks CTunableReserveTanks::s_tunable;
// @ 0x002F6DD4
void CTunableReserveTanks::declare(Declare<CTunableReserveTanks>& d) {
    using C = CTunableReserveTanks;
    d.field<&C::life>("fLifeTankSize", 99.0f);
    d.field<&C::energy>("fSETankSize", 500.0f);
    d.field<&C::missiles>("fMissileTankSize", 30.0f);
    d.field<&C::super_missiles>("fSuperMissileTankSize", 10.0f);
}

}  // namespace msr::game
