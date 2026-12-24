#include "game/tunables/metroid_tunables.h"

namespace msr::game {

template <class C> void MetroidFactors::declare_factors(Declare<C>& d) {
    d.template field<&C::core_wave_beam_boost>("fCoreWaveBeamWeaponBoost", 1.0f);
    d.template field<&C::core_spazer_beam_boost>("fCoreSpazerBeamWeaponBoost", 1.0f);
    d.template field<&C::core_plasma_beam_boost>("fCorePlasmaBeamWeaponBoost", 1.0f);
    d.template field<&C::core_wave_beam_boost_phase>("fCoreWaveBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::core_spazer_beam_boost_phase>("fCoreSpazerBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::core_plasma_beam_boost_phase>("fCorePlasmaBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::core_ice_beam>("fCoreIceBeam", 1.0f);
    d.template field<&C::core_charged_ice_beam>("fCoreChargedIceBeam", 1.0f);
    d.template field<&C::core_missile>("fCoreMissile", 1.0f);
    d.template field<&C::core_super_missile>("fCoreSuperMissile", 1.0f);
    d.template field<&C::mouth_wave_beam_boost>("fMouthWaveBeamWeaponBoost", 1.0f);
    d.template field<&C::mouth_spazer_beam_boost>("fMouthSpazerBeamWeaponBoost", 1.0f);
    d.template field<&C::mouth_plasma_beam_boost>("fMouthPlasmaBeamWeaponBoost", 1.0f);
    d.template field<&C::mouth_wave_beam_boost_phase>("fMouthWaveBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::mouth_spazer_beam_boost_phase>("fMouthSpazerBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::mouth_plasma_beam_boost_phase>("fMouthPlasmaBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::mouth_ice_beam>("fMouthIceBeam", 1.0f);
    d.template field<&C::mouth_charged_ice_beam>("fMouthChargedIceBeam", 1.0f);
    d.template field<&C::mouth_missile>("fMouthMissile", 1.0f);
    d.template field<&C::mouth_super_missile>("fMouthSuperMissile", 1.0f);
    d.template field<&C::grab_wave_beam_boost>("fGrabWaveBeamWeaponBoost", 1.0f);
    d.template field<&C::grab_spazer_beam_boost>("fGrabSpazerBeamWeaponBoost", 1.0f);
    d.template field<&C::grab_plasma_beam_boost>("fGrabPlasmaBeamWeaponBoost", 1.0f);
    d.template field<&C::grab_wave_beam_boost_phase>("fGrabWaveBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::grab_spazer_beam_boost_phase>("fGrabSpazerBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::grab_plasma_beam_boost_phase>("fGrabPlasmaBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.template field<&C::grab_ice_beam>("fGrabIceBeam", 1.0f);
    d.template field<&C::grab_charged_ice_beam>("fGrabChargedIceBeam", 1.0f);
    d.template field<&C::grab_missile>("fGrabMissile", 1.0f);
    d.template field<&C::grab_super_missile>("fGrabSuperMissile", 1.0f);
}

template <class C> void OmegaFactors::declare_omega_factors(Declare<C>& d) {
    declare_factors(d);
    d.template field<&C::shell_wave_beam_boost>("fDermoSkeletonWaveBeamWeaponBoostDamageFactor", 1.0f);
    d.template field<&C::shell_spazer_beam_boost>("fDermoSkeletonSpazerBeamWeaponBoostDamageFactor", 1.0f);
    d.template field<&C::shell_plasma_beam_boost>("fDermoSkeletonPlasmaBeamWeaponBoostDamageFactor", 1.0f);
    d.template field<&C::shell_wave_beam_boost_phase>("fDermoSkeletonWaveBeamWeaponBoostPhaseDisplacementDamageFactor",
                                                      1.0f);
    d.template field<&C::shell_spazer_beam_boost_phase>("fDermoSkeletonSpazerBeamWeaponBoostPhaseDisplacementDamageFactor",
                                                        1.0f);
    d.template field<&C::shell_plasma_beam_boost_phase>("fDermoSkeletonPlasmaBeamWeaponBoostPhaseDisplacementDamageFactor",
                                                        1.0f);
    d.template field<&C::shell_wave_beam_charge>("fDermoSkeletonWaveBeamChargeDamageFactor", 1.0f);
    d.template field<&C::shell_spazer_beam_charge>("fDermoSkeletonSpazerBeamChargeDamageFactor", 1.0f);
    d.template field<&C::shell_plasma_beam_charge>("fDermoSkeletonPlasmaBeamChargeDamageFactor", 1.0f);
    d.template field<&C::shell_wave_beam>("fDermoSkeletonWaveBeamDamageFactor", 1.0f);
    d.template field<&C::shell_spazer_beam>("fDermoSkeletonSpazerBeamDamageFactor", 1.0f);
    d.template field<&C::shell_plasma_beam>("fDermoSkeletonPlasmaBeamDamageFactor", 1.0f);
    d.template field<&C::shell_ice_beam_charge>("fDermoSkeletonIceBeamChargeDamageFactor", 1.0f);
    d.template field<&C::shell_ice_beam>("fDermoSkeletonIceBeamDamageFactor", 1.0f);
    d.template field<&C::shell_missile>("fDermoSkeletonMissileDamageFactor", 1.0f);
    d.template field<&C::shell_super_missile>("fDermoSkeletonSuperMissileDamageFactor", 1.0f);
}

constinit CClass CTunableCharClassAlphaAIComponent::s_class =
    a_tunable<CTunableCharClassAlphaAIComponent>("CTunableCharClassAlphaAIComponent");
CTunableCharClassAlphaAIComponent CTunableCharClassAlphaAIComponent::s_tunable;
// @ 0x003E634C
void CTunableCharClassAlphaAIComponent::declare(Declare<CTunableCharClassAlphaAIComponent>& d) { declare_factors(d); }

constinit CClass CTunableCharClassAlphaEvolvedAIComponent::s_class =
    a_tunable<CTunableCharClassAlphaEvolvedAIComponent>("CTunableCharClassAlphaEvolvedAIComponent");
CTunableCharClassAlphaEvolvedAIComponent CTunableCharClassAlphaEvolvedAIComponent::s_tunable;
// @ 0x003E6EBC
void CTunableCharClassAlphaEvolvedAIComponent::declare(Declare<CTunableCharClassAlphaEvolvedAIComponent>& d) {
    declare_factors(d);
}

constinit CClass CTunableCharClassGammaAIComponent::s_class =
    a_tunable<CTunableCharClassGammaAIComponent>("CTunableCharClassGammaAIComponent");
CTunableCharClassGammaAIComponent CTunableCharClassGammaAIComponent::s_tunable;
// @ 0x003E9F5C
void CTunableCharClassGammaAIComponent::declare(Declare<CTunableCharClassGammaAIComponent>& d) { declare_factors(d); }

constinit CClass CTunableCharClassGammaEvolvedAIComponent::s_class =
    a_tunable<CTunableCharClassGammaEvolvedAIComponent>("CTunableCharClassGammaEvolvedAIComponent");
CTunableCharClassGammaEvolvedAIComponent CTunableCharClassGammaEvolvedAIComponent::s_tunable;
// @ 0x003EA82C
void CTunableCharClassGammaEvolvedAIComponent::declare(Declare<CTunableCharClassGammaEvolvedAIComponent>& d) {
    declare_factors(d);
}

constinit CClass CTunableCharClassZetaAIComponent::s_class =
    a_tunable<CTunableCharClassZetaAIComponent>("CTunableCharClassZetaAIComponent");
CTunableCharClassZetaAIComponent CTunableCharClassZetaAIComponent::s_tunable;
// @ 0x003D5294
void CTunableCharClassZetaAIComponent::declare(Declare<CTunableCharClassZetaAIComponent>& d) { declare_factors(d); }

constinit CClass CTunableCharClassZetaEvolvedAIComponent::s_class =
    a_tunable<CTunableCharClassZetaEvolvedAIComponent>("CTunableCharClassZetaEvolvedAIComponent");
CTunableCharClassZetaEvolvedAIComponent CTunableCharClassZetaEvolvedAIComponent::s_tunable;
// @ 0x003D5A20
void CTunableCharClassZetaEvolvedAIComponent::declare(Declare<CTunableCharClassZetaEvolvedAIComponent>& d) {
    declare_factors(d);
}

constinit CClass CTunableCharClassOmegaAIComponent::s_class =
    a_tunable<CTunableCharClassOmegaAIComponent>("CTunableCharClassOmegaAIComponent");
CTunableCharClassOmegaAIComponent CTunableCharClassOmegaAIComponent::s_tunable;
// @ 0x003ED694
void CTunableCharClassOmegaAIComponent::declare(Declare<CTunableCharClassOmegaAIComponent>& d) { declare_omega_factors(d); }

constinit CClass CTunableCharClassOmegaEvolvedAIComponent::s_class =
    a_tunable<CTunableCharClassOmegaEvolvedAIComponent>("CTunableCharClassOmegaEvolvedAIComponent");
CTunableCharClassOmegaEvolvedAIComponent CTunableCharClassOmegaEvolvedAIComponent::s_tunable;
// @ 0x003EE26C
void CTunableCharClassOmegaEvolvedAIComponent::declare(Declare<CTunableCharClassOmegaEvolvedAIComponent>& d) {
    declare_omega_factors(d);
}

constinit CClass CTunableCharClassMetroidAIComponent::s_class =
    a_tunable<CTunableCharClassMetroidAIComponent>("CTunableCharClassMetroidAIComponent");
CTunableCharClassMetroidAIComponent CTunableCharClassMetroidAIComponent::s_tunable;
// @ 0x00412FF4
void CTunableCharClassMetroidAIComponent::declare(Declare<CTunableCharClassMetroidAIComponent>& d) {
    using C = CTunableCharClassMetroidAIComponent;
    d.field<&C::weapon_boost>("fWeaponBoostDamageFactor", 1.0f);
    d.field<&C::plasma_beam_charge>("fPlasmaBeamChargeDamageFactor", 0.2f);
    d.field<&C::missile>("fMissileDamageFactor", 1.0f);
    d.field<&C::super_missile>("fSuperMissileDamageFactor", 1.0f);
}

constinit CClass CTunableCharClassQueenAIComponent::s_class =
    a_tunable<CTunableCharClassQueenAIComponent>("CTunableCharClassQueenAIComponent");
CTunableCharClassQueenAIComponent CTunableCharClassQueenAIComponent::s_tunable;
// @ 0x003F1994
void CTunableCharClassQueenAIComponent::declare(Declare<CTunableCharClassQueenAIComponent>& d) {
    using C = CTunableCharClassQueenAIComponent;
    d.field<&C::ice_beam>("fIceBeamFactor", 1.0f);
    d.field<&C::charged_ice_beam>("fChargedIceBeamFactor", 1.0f);
    d.field<&C::missile>("fMissileFactor", 1.0f);
    d.field<&C::super_missile>("fSuperMissileFactor", 1.0f);
    d.field<&C::boost>("fWeaponBoostDamageFactor", 1.0f);
    d.field<&C::boost_phase>("fWeaponBoostDamagePhaseDisplacementFactor", 1.0f);
    d.field<&C::bomb>("fBombFactor", 5.0f);
    d.field<&C::power_bomb>("fPowerBombFactor", 7.0f);
    d.field<&C::stagger_ice_beam>("fStaggerIceBeamFactor", 1.0f);
    d.field<&C::stagger_charged_ice_beam>("fStaggerChargedIceBeamFactor", 1.0f);
    d.field<&C::stagger_missile>("fStaggerMissileFactor", 1.0f);
    d.field<&C::stagger_super_missile>("fStaggerSuperMissileFactor", 1.0f);
    d.field<&C::stagger_boost>("fStaggerWeaponBoostDamageFactor", 1.0f);
    d.field<&C::stagger_boost_phase>("fStaggerWeaponBoostDamagePhaseDisplacementFactor", 1.0f);
    d.field<&C::stunned_ice_beam>("fStunnedIceBeamFactor", 1.0f);
    d.field<&C::stunned_charged_ice_beam>("fStunnedChargedIceBeamFactor", 1.0f);
    d.field<&C::stunned_missile>("fStunnedMissileFactor", 1.0f);
    d.field<&C::stunned_super_missile>("fStunnedSuperMissileFactor", 1.0f);
    d.field<&C::stunned_boost>("fStunnedWeaponBoostDamageFactor", 1.0f);
    d.field<&C::stunned_boost_phase>("fStunnedWeaponBoostDamagePhaseDisplacementFactor", 1.0f);
    d.field<&C::final_stagger_life>("fFinalStaggerLife", 1000.0f);
    d.field<&C::final_stagger_max_bites>("iFinalStaggerMaxNumGiantBite", 2);
    d.field<&C::stage_2_life_share>("fLifePctToStartStage2", 0.85f);
    d.field<&C::stage_3_life_share>("fLifePctToStartStage3", 0.45f);
    d.field<&C::inside_max_damage>("fInsideMaxDamage", 2000.0f);
    d.field<&C::life_feedback_by_stages>("bLifeFeedbackByStages", false);
}

constinit CClass CTunableCharClassRidleyAIComponent::s_class =
    a_tunable<CTunableCharClassRidleyAIComponent>("CTunableCharClassRidleyAIComponent");
CTunableCharClassRidleyAIComponent CTunableCharClassRidleyAIComponent::s_tunable;
// @ 0x00401218
void CTunableCharClassRidleyAIComponent::declare(Declare<CTunableCharClassRidleyAIComponent>& d) {
    using C = CTunableCharClassRidleyAIComponent;
    d.field<&C::plasma_beam>("fPlasmaBeam", 1.0f);
    d.field<&C::plasma_beam_charge>("fPlasmaBeamCharge", 1.0f);
    d.field<&C::plasma_beam_boost>("fPlasmaBeamWeaponBoost", 1.0f);
    d.field<&C::plasma_beam_boost_phase>("fPlasmaBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.field<&C::ice_beam>("fIceBeam", 1.0f);
    d.field<&C::charged_ice_beam>("fChargedIceBeam", 1.0f);
    d.field<&C::missile>("fMissile", 1.0f);
    d.field<&C::super_missile>("fSuperMissile", 1.0f);
    d.field<&C::bomb>("fBomb", 1.0f);
    d.field<&C::power_bomb>("fPowerBomb", 1.0f);
    d.field<&C::spider_impulse>("fSpiderImpulse", 1.0f);
    d.field<&C::grab_plasma_beam>("fGrabPlasmaBeam", 1.0f);
    d.field<&C::grab_plasma_beam_charge>("fGrabPlasmaBeamCharge", 1.0f);
    d.field<&C::grab_plasma_beam_boost>("fGrabPlasmaBeamWeaponBoost", 1.0f);
    d.field<&C::grab_plasma_beam_boost_phase>("fGrabPlasmaBeamWeaponBoostPhaseDisplacement", 1.0f);
    d.field<&C::grab_ice_beam>("fGrabIceBeam", 1.0f);
    d.field<&C::grab_charged_ice_beam>("fGrabChargedIceBeam", 1.0f);
    d.field<&C::grab_missile>("fGrabMissile", 1.0f);
    d.field<&C::grab_super_missile>("fGrabSuperMissile", 1.0f);
    d.field<&C::grab_bomb>("fGrabBomb", 1.0f);
    d.field<&C::grab_power_bomb>("fGrabPowerBomb", 1.0f);
    d.field<&C::grab_spider_impulse>("fGrabSpiderImpulse", 1.0f);
}

constinit CClass CTunableCharClassManicMinerBotAIComponent::s_class =
    a_tunable<CTunableCharClassManicMinerBotAIComponent>("CTunableCharClassManicMinerBotAIComponent");
CTunableCharClassManicMinerBotAIComponent CTunableCharClassManicMinerBotAIComponent::s_tunable;
// @ 0x004413C4
void CTunableCharClassManicMinerBotAIComponent::declare(Declare<CTunableCharClassManicMinerBotAIComponent>& d) {
    using C = CTunableCharClassManicMinerBotAIComponent;
    d.field<&C::head_plasma_beam>("fHeadPlasmaBeamDamageFactor", 1.0f);
    d.field<&C::head_plasma_beam_charge>("fHeadPlasmaBeamChargeDamageFactor", 1.0f);
    d.field<&C::head_plasma_beam_boost>("fHeadPlasmaBeamWeaponBoostDamageFactor", 1.0f);
    d.field<&C::head_plasma_beam_boost_phase>("fHeadPlasmaBeamWeaponBoostPhaseDisplacementDamageFactor", 1.0f);
    d.field<&C::head_missile>("fHeadMissileDamageFactor", 1.0f);
    d.field<&C::head_super_missile>("fHeadSuperMissileDamageFactor", 1.0f);
    d.field<&C::head_bomb>("fHeadBombDamageFactor", 1.0f);
}

constinit CClass CTunableManicMinerBotHiddenMovement::s_class =
    a_tunable<CTunableManicMinerBotHiddenMovement>("CTunableManicMinerBotHiddenMovement");
CTunableManicMinerBotHiddenMovement CTunableManicMinerBotHiddenMovement::s_tunable;
// @ 0x00418D0C
void CTunableManicMinerBotHiddenMovement::declare(Declare<CTunableManicMinerBotHiddenMovement>& d) {
    using C = CTunableManicMinerBotHiddenMovement;
    d.field<&C::camera_extra_z_distance>("m_fCameraExtraZDist", 2400.0f);
    d.field<&C::camera_safe_zone>("m_fCameraSafeZone", 0.7f);
    d.field<&C::rubber_band_min_distance>("m_fRubberBandMinDistance", 1500.0f);
    d.field<&C::rubber_band_max_distance>("m_fRubberBandMaxDistance", 2000.0f);
    d.field<&C::rubber_band_min_distance_speed_factor>("m_fRubberBandMinDistanceSpeedFactor", 1.0f);
    d.field<&C::rubber_band_max_distance_speed_factor>("m_fRubberBandMaxDistanceSpeedFactor", 1.5f);
}

constinit CClass CTunableZetaAIComponent::s_class = a_tunable<CTunableZetaAIComponent>("CTunableZetaAIComponent");
CTunableZetaAIComponent CTunableZetaAIComponent::s_tunable;
// @ 0x002FD348
void CTunableZetaAIComponent::declare(Declare<CTunableZetaAIComponent>& d) {
    using C = CTunableZetaAIComponent;
    d.field<&C::fire_arc_ball_speed>("m_fFireArcAttackFireBallSpeed", 960.00006f);
    d.field<&C::bouncing_fire_ball_speed>("m_fBouncingFireAttackFireBallSpeed", 500.0f);
}

}  // namespace msr::game
