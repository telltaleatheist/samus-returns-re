#include "game/tunables/world_tunables.h"

namespace msr::game {

constinit CClass CTunableMusicVolume::s_class = a_tunable<CTunableMusicVolume>("CTunableMusicVolume");
CTunableMusicVolume CTunableMusicVolume::s_tunable;
// @ 0x0026F460
void CTunableMusicVolume::declare(Declare<CTunableMusicVolume>& d) {
    d.field<&CTunableMusicVolume::in_menu>("fVolumeInMenu", 0.7f);
}

constinit CClass CTunableSubAreaManager::s_class = a_tunable<CTunableSubAreaManager>("CTunableSubAreaManager");
CTunableSubAreaManager CTunableSubAreaManager::s_tunable;
// @ 0x002DF180
void CTunableSubAreaManager::declare(Declare<CTunableSubAreaManager>& d) {
    using C = CTunableSubAreaManager;
    d.field<&C::max_lights_fade_out_time>("m_fMaxFadeOutTimeLights", 1.2f);
    d.field<&C::max_lights_fade_in_time>("m_fMaxFadeInTimeLights", 0.9f);
}

constinit CClass Reverb::s_class = a_tunable<Reverb>("Reverb");
Reverb Reverb::s_tunable;
// @ 0x0059B11C
void Reverb::declare(Declare<Reverb>& d) {
    using C = Reverb;
    d.property<&C::get_reflection_time, &C::set_reflection_time>("m_uReflectionTime", 60);
    d.property<&C::get_fused_time, &C::set_fused_time>("m_uFusedTime", 4000);
    d.property<&C::get_pre_delay_time, &C::set_pre_delay_time>("m_uPreDelayTime", 100);
    d.property<&C::get_coloration, &C::set_coloration>("m_fColoration", 0.5f);
    d.property<&C::get_damping, &C::set_damping>("m_fDamping", 0.4f);
    d.property<&C::get_early_gain, &C::set_early_gain>("m_fEarlyGain", 0.6f);
    d.property<&C::get_fused_gain, &C::set_fused_gain>("m_fFusedGain", 0.4f);
    d.property<&C::get_high_pass_damping, &C::set_high_pass_damping>("m_bUseHpfDamping", false);
    d.property<&C::get_comb_0_frames, &C::set_comb_0_frames>("m_uFilterSizeComb0", 19);
    d.property<&C::get_comb_1_frames, &C::set_comb_1_frames>("m_uFilterSizeComb1", 23);
    d.property<&C::get_all_pass_frames, &C::set_all_pass_frames>("m_uFilterSizeAllpass", 13);
}

constinit CClass SoundModifiers::s_class = a_tunable<SoundModifiers>("SoundModifiers");
SoundModifiers SoundModifiers::s_tunable;
// @ 0x00598714
void SoundModifiers::declare(Declare<SoundModifiers>& d) {
    d.field<&SoundModifiers::headphones_volume_factor>("m_fHeadPhonesMultiplier", 1.0f);
}

constinit CClass CTunableADNComponent::s_class = a_tunable<CTunableADNComponent>("CTunableADNComponent");
CTunableADNComponent CTunableADNComponent::s_tunable;
// @ 0x0038C908
void CTunableADNComponent::declare(Declare<CTunableADNComponent>&) {}

constinit CClass CTunableADNScannerUserComponent::s_class =
    a_tunable<CTunableADNScannerUserComponent>("CTunableADNScannerUserComponent");
CTunableADNScannerUserComponent CTunableADNScannerUserComponent::s_tunable;
// @ 0x003C19E4
void CTunableADNScannerUserComponent::declare(Declare<CTunableADNScannerUserComponent>& d) {
    using C = CTunableADNScannerUserComponent;
    d.field<&C::follow_camera_min_z>("m_fFollowADNCameraMinZ", 1000.0f);
    d.field<&C::follow_camera_max_z>("m_fFollowADNCameraMaxZ", 1500.0f);
    d.field<&C::follow_camera_min_z_distance>("m_fFollowADNCameraMinZDistance", 1000.0f);
    d.field<&C::follow_camera_max_z_distance>("m_fFollowADNCameraMaxZDistance", 50.0f);
    d.field<&C::follow_camera_no_scene_offset_distance>("m_fFollowADNCameraNoSceneOffsetDistance", 1000.0f);
    d.field<&C::follow_camera_exit_interp>("m_fFollowADNCameraExitInterp", 1.0f);
    d.field<&C::follow_camera_exit_interp_time>("m_fFollowADNCameraExitInterpTime", 1.25f);
    d.field<&C::follow_camera_exit_interp_in_scene_time>("m_fFollowADNCameraExitInterpInSceneTime", 1.25f);
    d.field<&C::min_travel_distance_x>("m_fMinADNTravelDistanceX", 350.0f);
    d.field<&C::max_travel_distance_x>("m_fMaxADNTravelDistanceX", 900.0f);
    d.field<&C::scan_material_fx>("m_sScanMatFX", "scanmat");
    d.field<&C::first_time_fade_step_time>("m_fFirstTimeStateFadeStepTime", 0.4f);
    d.field<&C::first_time_faded_idle_time>("m_fFirstTimeStateFadedIdleTime", 0.1f);
}

constinit CClass CTunableDroppable::s_class = a_tunable<CTunableDroppable>("CTunableDroppable");
CTunableDroppable CTunableDroppable::s_tunable;
// @ 0x00362450
void CTunableDroppable::declare(Declare<CTunableDroppable>& d) {
    using C = CTunableDroppable;
    d.field<&C::spawn_speed_factor>("m_fSpawnSpeedFactor", 2.0f);
    d.field<&C::max_spawn_velocity>("m_fMaxSpawnVelocity", 300.0f);
}

constinit CClass CTunableDropComponent::s_class = a_tunable<CTunableDropComponent>("CTunableDropComponent");
CTunableDropComponent CTunableDropComponent::s_tunable;
// @ 0x002B5AFC
void CTunableDropComponent::declare(Declare<CTunableDropComponent>& d) {
    using C = CTunableDropComponent;
    d.field<&C::crazy_min_energy>("iCrazyMinSpecialEnergyDefault", 3);
    d.field<&C::crazy_max_energy>("iCrazyMaxSpecialEnergyDefault", 3);
    d.field<&C::crazy_min_big_energy>("iCrazyMinSpecialEnergyBigDefault", 2);
    d.field<&C::crazy_max_big_energy>("iCrazyMaxSpecialEnergyBigDefault", 2);
    d.field<&C::drop_energy_when_no_abilities_mode>("iDropSpecialEnergyWhenNoAbilitiesMode", 2);
    d.field<&C::fade_energy_when_no_abilities>("bFadeSpecialEnergyWhenNoAbilities", true);
    d.field<&C::time_to_fade>("fTimeToFade", 1.5f);
    d.field<&C::use_crazy_weapon_boost>("bUseCrazyWeaponBoostConfiguration", false);
}

constinit CClass CTunableDroppableBillboard::s_class = a_tunable<CTunableDroppableBillboard>("CTunableDroppableBillboard");
CTunableDroppableBillboard CTunableDroppableBillboard::s_tunable;
// @ 0x003C8304
void CTunableDroppableBillboard::declare(Declare<CTunableDroppableBillboard>& d) {
    using C = CTunableDroppableBillboard;
    d.field<&C::spawn_speed_factor>("m_fSpawnSpeedFactor", 2.0f);
    d.field<&C::max_spawn_velocity>("m_fMaxSpawnVelocity", 300.0f);
    d.field<&C::max_time_alive>("m_fMaxTimeAlive", 7.0f);
    d.field<&C::time_to_start_blinking>("m_fTimeToStartBlinking", 4.5f);
    d.field<&C::blink_period>("m_fBlinkPeriod", 0.25f);
    d.field<&C::max_squared_distance_to_absorb>("m_fMaxSqrDistanceToAbsorb", 1690000.0f);
    d.field<&C::missile_current>("m_sMissileCurrent", "ITEM_WEAPON_MISSILE_CURRENT");
    d.field<&C::missile_max>("m_sMissileMax", "ITEM_WEAPON_MISSILE_MAX");
    d.field<&C::super_missile_current>("m_sSuperMissileCurrent", "ITEM_WEAPON_SUPER_MISSILE_CURRENT");
    d.field<&C::super_missile_max>("m_sSuperMissileMax", "ITEM_WEAPON_SUPER_MISSILE_MAX");
    d.field<&C::power_bomb_current>("m_sPowerBombCurrent", "ITEM_WEAPON_POWER_BOMB_CURRENT");
    d.field<&C::power_bomb_max>("m_sPowerBombMax", "ITEM_WEAPON_POWER_BOMB_MAX");
    d.field<&C::life_amount>("m_fLifeAmount", 10.0f);
    d.field<&C::life_big_amount>("m_fLifeBigAmount", 20.0f);
    d.field<&C::energy_amount>("m_fSpecialEnergyAmount", 10.0f);
    d.field<&C::energy_big_amount>("m_fSpecialEnergyBigAmount", 25.0f);
    d.field<&C::missile_amount>("m_fMissileAmount", 5.0f);
    d.field<&C::super_missile_amount>("m_fSuperMissileAmount", 5.0f);
    d.field<&C::power_bomb_amount>("m_fPowerBombAmount", 5.0f);
    d.field<&C::time_spawning>("m_fTimeSpawning", 0.8f);
    d.field<&C::time_spawning_melee>("m_fTimeSpawningMelee", 0.3f);
    d.field<&C::time_to_be_collectible>("m_fTimeToBeCollectible", 0.15f);
}

constinit CClass CTunableDoorLifeComponent::s_class = a_tunable<CTunableDoorLifeComponent>("CTunableDoorLifeComponent");
CTunableDoorLifeComponent CTunableDoorLifeComponent::s_tunable;
// @ 0x0032EE70
void CTunableDoorLifeComponent::declare(Declare<CTunableDoorLifeComponent>& d) {
    using C = CTunableDoorLifeComponent;
    d.field<&C::phase_displacement_factor_override>("m_fPhaseDisplacementFactorOverride", 0.4f);
}

constinit CClass CTunableUnlockAreaSmartObjectComponent::s_class =
    a_tunable<CTunableUnlockAreaSmartObjectComponent>("CTunableUnlockAreaSmartObjectComponent");
CTunableUnlockAreaSmartObjectComponent CTunableUnlockAreaSmartObjectComponent::s_tunable;
// @ 0x00431FE8
void CTunableUnlockAreaSmartObjectComponent::declare(Declare<CTunableUnlockAreaSmartObjectComponent>& d) {
    using C = CTunableUnlockAreaSmartObjectComponent;
    d.field<&C::ignore_input_time>("m_fIgnoreInputTime", 0.333f);
    d.field<&C::dialog_id>("m_sDialogID", "");
}

constinit CClass CTunableMetroidRadar::s_class = a_tunable<CTunableMetroidRadar>("CTunableMetroidRadar");
CTunableMetroidRadar CTunableMetroidRadar::s_tunable;
// @ 0x004A3D90
void CTunableMetroidRadar::declare(Declare<CTunableMetroidRadar>& d) {
    using C = CTunableMetroidRadar;
    d.field<&C::detection_distance_in_tiles>("m_fDetectionDistanceInTiles", 3.0f);
    d.field<&C::min_blink_speed>("m_fMinBlinkSpeed", 0.5f);
    d.field<&C::max_blink_speed>("m_fMaxBlinkSpeed", 5.5f);
    d.field<&C::unit_length>("m_fUnitLength", 800.0f);
    d.field<&C::update_frequency>("m_fUpdateFrequency", 0.13333334f);
}

constinit CClass CTunableMinimapScenario::s_class = a_tunable<CTunableMinimapScenario>("CTunableMinimapScenario");
CTunableMinimapScenario CTunableMinimapScenario::s_tunable;
// @ 0x004E6984
void CTunableMinimapScenario::declare(Declare<CTunableMinimapScenario>& d) {
    d.field<&CTunableMinimapScenario::scanning_pulse_radius_in_tiles>("m_iScanningPulseRadiusInTiles", 2);
}

constinit CClass CShapeEditorTunables::s_class = a_tunable<CShapeEditorTunables>("CShapeEditorTunables");
CShapeEditorTunables CShapeEditorTunables::s_tunable;
// @ 0x00545E70
void CShapeEditorTunables::declare(Declare<CShapeEditorTunables>& d) {
    using C = CShapeEditorTunables;
    d.field<&C::edge_selection_radius>("fEdgeSelectionRadius", 20.0f);
    d.field<&C::vertex_selection_radius>("fVertexSelectionRadius", 15.0f);
}

constinit CClass CTunableCutscene::s_class = a_tunable<CTunableCutscene>("CTunableCutscene");
CTunableCutscene CTunableCutscene::s_tunable;
// @ 0x0059C420
void CTunableCutscene::declare(Declare<CTunableCutscene>& d) {
    d.field<&CTunableCutscene::listener_to_target_distance>("fDistanceListenerToTarget", 50.0f);
}

constinit CClass CTunableTriggerComponent::s_class = a_tunable<CTunableTriggerComponent>("CTunableTriggerComponent");
CTunableTriggerComponent CTunableTriggerComponent::s_tunable;
// @ 0x00322BBC
void CTunableTriggerComponent::declare(Declare<CTunableTriggerComponent>& d) {
    using C = CTunableTriggerComponent;
    d.field<&C::water_reverb>("m_iWaterReverb", -1);
    d.field<&C::water_low_pass_filter>("m_iWaterLowPassFilter", 1550);
    d.field<&C::lava_reverb>("m_iLavaReverb", -1);
    d.field<&C::lava_low_pass_filter>("m_iLavaLowPassFilter", 1900);
}

constinit CClass CTunableCredits::s_class = a_tunable<CTunableCredits>("CTunableCredits");
CTunableCredits CTunableCredits::s_tunable;
// @ 0x002601DC
void CTunableCredits::declare(Declare<CTunableCredits>& d) {
    using C = CTunableCredits;
    d.field<&C::diorama_fade_in_time>("m_fDioramaFadeInTime", 2.5f);
    d.field<&C::diorama_fade_out_time>("m_fDioramaFadeOutTime", 2.5f);
    d.field<&C::camera_offset_x>("m_fOffsetCameraX", 400.0f);
    d.property<&C::get_title_color, &C::set_title_color>("m_vColorTitle", {1.0f, 1.0f, 1.0f});
    d.property<&C::get_subtitle_color, &C::set_subtitle_color>("m_vColorSubtitle", {1.0f, 1.0f, 1.0f});
    d.property<&C::get_entry_color, &C::set_entry_color>("m_vColorEntry", {1.0f, 1.0f, 1.0f});
    d.field<&C::time_between_letters>("m_fTimeBetweenLetters", 0.15f);
    d.field<&C::fade_time>("m_fTimeFadeTime", 0.25f);
    d.field<&C::time_to_fade>("m_fTimeToFade", 3.0f);
    d.field<&C::wait_time_to_fall>("m_fWaitTimeToFall", 2.0f);
    d.field<&C::zero_suit_time>("m_fTimeZeroSuit", 14400.0f);
    d.field<&C::no_shield_suit_time>("m_fTimeNoShieldSuit", 28800.0f);
    d.field<&C::time_to_press_start_to_skip>("m_fTimeToPressStartToSkip", 4.0f);
    d.field<&C::diorama_stereo_factor>("m_fFactorStereoDioramas", 0.4f);
    d.field<&C::first_diorama_delay>("m_fDelayFirstDiorama", 10.0f);
}

constinit CClass CTunableArenaManager::s_class = a_tunable<CTunableArenaManager>("CTunableArenaManager");
CTunableArenaManager CTunableArenaManager::s_tunable;
// @ 0x002A3DE4
void CTunableArenaManager::declare(Declare<CTunableArenaManager>& d) {
    d.field<&CTunableArenaManager::select_previous_arena_probability>("m_fSelectPreviousArenaProbability", 0.25f);
}

}  // namespace msr::game
