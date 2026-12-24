#include "game/tunables/weapon_tunables.h"

namespace msr::game {

constinit CClass CTunablePowerBeam::s_class = a_tunable<CTunablePowerBeam>("CTunablePowerBeam");
CTunablePowerBeam CTunablePowerBeam::s_tunable;
// @ 0x002AFCC0
void CTunablePowerBeam::declare(Declare<CTunablePowerBeam>& d) {
    using C = CTunablePowerBeam;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::charge_damage_factor>("m_fChargeDamageMult", 0.0f);
    d.field<&C::boost_metroid_damage_factor>("m_fWeaponBoostMetroidDamageMult", 0.3f);
    d.field<&C::heat>("m_fHeat", 0.5f);
}

constinit CClass CTunableIceBeam::s_class = a_tunable<CTunableIceBeam>("CTunableIceBeam");
CTunableIceBeam CTunableIceBeam::s_tunable;
// @ 0x0024DD44
void CTunableIceBeam::declare(Declare<CTunableIceBeam>& d) {
    using C = CTunableIceBeam;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::charge_damage_factor>("m_fChargeDamageMult", 0.0f);
    d.field<&C::metroid_damage_factor>("m_fMetroidDamageMult", 3.0f);
    d.field<&C::heat>("m_fHeat", 0.55f);
}

constinit CClass CTunableWaveBeam::s_class = a_tunable<CTunableWaveBeam>("CTunableWaveBeam");
CTunableWaveBeam CTunableWaveBeam::s_tunable;
// @ 0x00277750
void CTunableWaveBeam::declare(Declare<CTunableWaveBeam>& d) {
    using C = CTunableWaveBeam;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::charge_damage_factor>("m_fChargeDamageMult", 0.0f);
    d.field<&C::boost_metroid_damage_factor>("m_fWeaponBoostMetroidDamageMult", 0.3f);
    d.field<&C::boost_energy>("m_fWeaponBoostSpecialEnergyConsumption", 7.0f);
    d.field<&C::boost_energy_with_phase>("m_fWeaponBoostSpecialEnergyConsumptionWithPD", 15.0f);
    d.field<&C::max_heat>("m_fMaximumHeat", 0.75f);
    d.field<&C::boost_max_heat>("m_fWeaponBoostMaximumHeat", 0.85f);
    d.field<&C::boost_burst_max_heat>("m_fWeaponBoostBurstMaximumHeat", 1.0f);
    d.field<&C::boost_burst_camera_fx>("m_sWeaponBoostBurstCameraFXPreset", "WAVEBEAM_WEAPON_BOOST");
    d.field<&C::heat_per_shot>("m_fFractionOfHeatAddedPerShot", 0.05f);
    d.field<&C::heat_per_boost_shot>("m_fFractionOfHeatAddedPerWeaponBoostShot", 0.05f);
    d.field<&C::heat_per_boost_burst_shot>("m_fFractionOfHeatAddedPerWeaponBoostBurstShot", 0.01f);
}

constinit CClass CTunableSpazerBeam::s_class = a_tunable<CTunableSpazerBeam>("CTunableSpazerBeam");
CTunableSpazerBeam CTunableSpazerBeam::s_tunable;
// @ 0x002CDC0C
void CTunableSpazerBeam::declare(Declare<CTunableSpazerBeam>& d) {
    using C = CTunableSpazerBeam;
    d.field<&C::perpendicular_offset>("m_fPerpendicularOffsetSize", 500.0f);
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::charge_damage_factor>("m_fChargeDamageMult", 0.0f);
    d.field<&C::boost_energy>("m_fWeaponBoostSpecialEnergyConsumption", 7.0f);
    d.field<&C::boost_energy_with_phase>("m_fWeaponBoostSpecialEnergyConsumptionWithPD", 15.0f);
    d.field<&C::boost_metroid_damage_factor>("m_fWeaponBoostMetroidDamageMult", 0.3f);
    d.field<&C::boost_burst_camera_fx>("m_sWeaponBoostBurstCameraFXPreset", "SPAZERBEAM_WEAPON_BOOST");
    d.field<&C::max_heat>("m_fMaximumHeat", 0.6f);
    d.field<&C::boost_max_heat>("m_fWeaponBoostMaximumHeat", 0.85f);
    d.field<&C::boost_burst_max_heat>("m_fWeaponBoostBurstMaximumHeat", 1.0f);
    d.field<&C::heat_per_shot>("m_fFractionOfHeatAddedPerShot", 0.05f);
    d.field<&C::heat_per_boost_shot>("m_fFractionOfHeatAddedPerWeaponBoostShot", 0.05f);
    d.field<&C::heat_per_boost_burst_shot>("m_fFractionOfHeatAddedPerWeaponBoostBurstShot", 0.01f);
}

constinit CClass CTunablePlasmaBeam::s_class = a_tunable<CTunablePlasmaBeam>("CTunablePlasmaBeam");
CTunablePlasmaBeam CTunablePlasmaBeam::s_tunable;
// @ 0x002C2B44
void CTunablePlasmaBeam::declare(Declare<CTunablePlasmaBeam>& d) {
    using C = CTunablePlasmaBeam;
    d.field<&C::perpendicular_offset>("m_fPerpendicularOffsetSize", 500.0f);
    d.field<&C::extra_projectile_length>("m_fExtraProjectileLength", 150.0f);
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::charge_damage_factor>("m_fChargeDamageMult", 0.0f);
    d.field<&C::boost_energy>("m_fWeaponBoostSpecialEnergyConsumption", 7.0f);
    d.field<&C::boost_energy_with_phase>("m_fWeaponBoostSpecialEnergyConsumptionWithPD", 15.0f);
    d.field<&C::boost_metroid_damage_factor>("m_fWeaponBoostMetroidDamageMult", 0.3f);
    d.field<&C::max_heat>("m_fMaximumHeat", 0.7f);
    d.field<&C::boost_max_heat>("m_fWeaponBoostMaximumHeat", 0.85f);
    d.field<&C::boost_burst_max_heat>("m_fWeaponBoostBurstMaximumHeat", 1.0f);
    d.field<&C::boost_burst_camera_fx>("m_sWeaponBoostBurstCameraFXPreset", "PLASMABEAM_WEAPON_BOOST");
    d.field<&C::heat_per_shot>("m_fFractionOfHeatAddedPerShot", 0.05f);
    d.field<&C::heat_per_boost_shot>("m_fFractionOfHeatAddedPerWeaponBoostShot", 0.05f);
    d.field<&C::heat_per_boost_burst_shot>("m_fFractionOfHeatAddedPerWeaponBoostBurstShot", 0.01f);
}

constinit CClass CTunableMissile::s_class = a_tunable<CTunableMissile>("CTunableMissile");
CTunableMissile CTunableMissile::s_tunable;
// @ 0x00252284
void CTunableMissile::declare(Declare<CTunableMissile>& d) {
    using C = CTunableMissile;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::heat>("m_fHeat", 0.7f);
}

constinit CClass CTunableSuperMissile::s_class = a_tunable<CTunableSuperMissile>("CTunableSuperMissile");
CTunableSuperMissile CTunableSuperMissile::s_tunable;
// @ 0x002F84F8
void CTunableSuperMissile::declare(Declare<CTunableSuperMissile>& d) {
    using C = CTunableSuperMissile;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::heat>("m_fHeat", 0.75f);
}

constinit CClass CTunableBomb::s_class = a_tunable<CTunableBomb>("CTunableBomb");
CTunableBomb CTunableBomb::s_tunable;
// @ 0x00594F44
void CTunableBomb::declare(Declare<CTunableBomb>& d) {
    using C = CTunableBomb;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::heat>("m_fHeat", 0.4f);
}

constinit CClass CTunablePowerBomb::s_class = a_tunable<CTunablePowerBomb>("CTunablePowerBomb");
CTunablePowerBomb CTunablePowerBomb::s_tunable;
// @ 0x002B0DAC
void CTunablePowerBomb::declare(Declare<CTunablePowerBomb>& d) {
    using C = CTunablePowerBomb;
    d.field<&C::damage>("m_fDamageAmount", 0.0f);
    d.property<&C::source_names, &C::add_source>("sDamageSource", "");
    d.field<&C::heat>("m_fHeat", 0.7f);
}

constinit CClass CTunableGrappleBeamGun::s_class = a_tunable<CTunableGrappleBeamGun>("CTunableGrappleBeamGun");
CTunableGrappleBeamGun CTunableGrappleBeamGun::s_tunable;
// @ 0x002D6468
void CTunableGrappleBeamGun::declare(Declare<CTunableGrappleBeamGun>& d) {
    using C = CTunableGrappleBeamGun;
    d.field<&C::damage>("m_fDamageAmount", 25.0f);
    d.field<&C::heat>("m_fHeat", 0.3f);
}

constinit CClass CTunableGrappleBeamComponent::s_class =
    a_tunable<CTunableGrappleBeamComponent>("CTunableGrappleBeamComponent");
CTunableGrappleBeamComponent CTunableGrappleBeamComponent::s_tunable;
// @ 0x0039A3F0
void CTunableGrappleBeamComponent::declare(Declare<CTunableGrappleBeamComponent>& d) {
    using C = CTunableGrappleBeamComponent;
    d.field<&C::advance_speed>("m_fAdvanceSpeed", 3500.0f);
    d.field<&C::retract_speed>("m_fRetractSpeed", 8000.0f);
    d.field<&C::max_length>("m_fMaxLength", 1100.0f);
}

constinit CClass CTunableGun::s_class = a_tunable<CTunableGun>("CTunableGun");
CTunableGun CTunableGun::s_tunable;
// @ 0x0051A948
void CTunableGun::declare(Declare<CTunableGun>& d) {
    using C = CTunableGun;
    d.field<&C::check_back_default_distance>("fCheckBackDefaultDistance", 90.0f);
    d.field<&C::check_back_analog_distance>("fCheckBackAnalogDistance", 120.0f);
    d.field<&C::check_back_analog_fall_distance>("fCheckBackAnalogFallDistance", 140.0f);
    d.field<&C::check_back_hang_distance>("fCheckBackHangDistance", 120.0f);
    d.field<&C::hit_missed_modifier_duration>("fTimeHitMissedModifierDuration", 0.7f);
    d.field<&C::hit_missed_modifier_volume>("fVolumeHitMissedModifier", 0.2f);
}

constinit CClass CTunableSamusGunComponent::s_class = a_tunable<CTunableSamusGunComponent>("CTunableSamusGunComponent");
CTunableSamusGunComponent CTunableSamusGunComponent::s_tunable;
// @ 0x0034D100
void CTunableSamusGunComponent::declare(Declare<CTunableSamusGunComponent>& d) {
    using C = CTunableSamusGunComponent;
    d.field<&C::screw_attack_damage>("m_fScrewAttackDamage", 75.0f);
    d.field<&C::boost_burst_rate_of_fire>("m_iWeaponBoostBurstDefaultRateOfFire", 1);
}

constinit CClass CTunableAim::s_class = a_tunable<CTunableAim>("CTunableAim");
CTunableAim CTunableAim::s_tunable;
// @ 0x0029E4DC
void CTunableAim::declare(Declare<CTunableAim>& d) {
    using C = CTunableAim;
    d.field<&C::locked_color_0>("m_vLaserLockedColor0", {1.0f, 0.0f, 0.0f});
    d.field<&C::locked_alpha_0>("m_fLaserLockedAlpha0", 0.75f);
    d.field<&C::unlocked_color_0>("m_vLaserUnlockedColor0", {1.0f, 0.0f, 0.0f});
    d.field<&C::unlocked_alpha_0>("m_fLaserUnlockedAlpha0", 0.45f);
    d.field<&C::locked_color_2>("m_vLaserLockedColor2", {0.3f, 0.3f, 0.3f});
    d.field<&C::unlocked_color_2>("m_vLaserUnlockedColor2", {0.3f, 0.3f, 0.3f});
    d.field<&C::locked_scale>("m_fLaserLockedScale", 2.0f);
    d.field<&C::unlocked_scale>("m_fLaserUnlockedScale", 1.0f);
    d.field<&C::grapple_locked_color_0>("m_vGrappleLaserLockedColor0", {0.0f, 1.0f, 1.0f});
    d.field<&C::grapple_unlocked_color_0>("m_vGrappleLaserUnlockedColor0", {0.0f, 0.0f, 1.0f});
    d.field<&C::grapple_locked_color_2>("m_vGrappleLaserLockedColor2", {0.3f, 0.3f, 0.3f});
    d.field<&C::grapple_unlocked_color_2>("m_vGrappleLaserUnlockedColor2", {0.3f, 0.3f, 0.3f});
}

}  // namespace msr::game
