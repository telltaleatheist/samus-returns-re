// The list of every ported class. A class that isn't here doesn't exist for the game: tests/reflection/registrations.py
// fails when one is missing or out of order.
#include "game/behavior/arachnus_behaviors.h"
#include "game/behavior/autoad_behaviors.h"
#include "game/behavior/baby_behaviors.h"
#include "game/behavior/base_condition.h"
#include "game/behavior/behavior_tree.h"
#include "game/behavior/behaviors.h"
#include "game/behavior/boss_behaviors.h"
#include "game/behavior/gamma_behaviors.h"
#include "game/behavior/glowfly_behaviors.h"
#include "game/behavior/goto_behaviors.h"
#include "game/behavior/larva_behaviors.h"
#include "game/behavior/level_path_behaviors.h"
#include "game/behavior/path_behaviors.h"
#include "game/behavior/path_return_behaviors.h"
#include "game/behavior/target_conditions.h"
#include "game/behavior/tsumuri_behaviors.h"
#include "game/behavior/value_behaviors.h"
#include "game/behavior/wallfire_behaviors.h"
#include "game/behavior/omega_behaviors.h"
#include "game/behavior/ridley_behaviors.h"
#include "game/behavior/zeta_behaviors.h"
#include "game/behavior/composites.h"
#include "game/behavior/target_distance_condition.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/camera/death_camera.h"
#include "game/camera/diggernaut_camera.h"
#include "game/camera/dna_camera.h"
#include "game/camera/melee_camera.h"
#include "game/camera/metroid_camera.h"
#include "game/camera/queen_camera.h"
#include "game/camera/ridley_camera.h"
#include "game/graphics/animation_nodes.h"
#include "game/menus/display_container.h"
#include "game/menus/display_object.h"
#include "game/menus/hud.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_text.h"
#include "game/menus/sprite.h"
#include "game/reflection/class.h"
#include "game/reflection/class_table.h"
#include "game/tunables/ability_tunables.h"
#include "game/tunables/enemy_shield.h"
#include "game/tunables/enemy_tunables.h"
#include "game/tunables/metroid_tunables.h"
#include "game/tunables/samus_tunables.h"
#include "game/tunables/tunable.h"
#include "game/tunables/weapon_tunables.h"
#include "game/tunables/world_tunables.h"
#include "game/world/blob_thrower_ai.h"
#include "game/world/blocking_plant_ai.h"
#include "game/world/ability_component.h"
#include "game/world/actor_class_parts.h"
#include "game/world/ai_component.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/queen_ai.h"
#include "game/world/queen_inside.h"
#include "game/world/queen_plasma_balls.h"
#include "game/world/diggernaut_wall.h"
#include "game/world/diggernaut_chase.h"
#include "game/world/diggernaut_lasers.h"
#include "game/world/diggernaut_vortex.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/dna_movement.h"
#include "game/world/dna_taking.h"
#include "game/world/fake_physics_movement.h"
#include "game/world/finish_in_limits_attack.h"
#include "game/world/alpha_ai.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/drivel_ai.h"
#include "game/world/drivel_stronger.h"
#include "game/world/gawron_ai.h"
#include "game/world/hornoad_spit.h"
#include "game/world/electric_mines.h"
#include "game/world/boss_ai.h"
#include "game/world/gullugg_ai.h"
#include "game/world/halzyn_ai.h"
#include "game/world/hornoad_ai.h"
#include "game/world/hornoad_stronger_ai.h"
#include "game/world/gravitt_ai.h"
#include "game/world/interpolation_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/baby_movement.h"
#include "game/world/larva_ai.h"
#include "game/world/moto_ai.h"
#include "game/world/ridley_storm.h"
#include "game/world/rock_icicle.h"
#include "game/world/moheek_ai.h"
#include "game/world/ai_navigation.h"
#include "game/world/ai_states.h"
#include "game/world/aim_component.h"
#include "game/world/ai_attack_component.h"
#include "game/world/attack_component.h"
#include "game/world/attack_settings.h"
#include "game/world/damage_component.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_ball.h"
#include "game/world/arachnus_shots.h"
#include "game/world/area_components.h"
#include "game/world/autoad_ai.h"
#include "game/world/autrack_ai.h"
#include "game/world/bee_swarm.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_parts.h"
#include "game/world/bomb_fan.h"
#include "game/world/bomb_movement.h"
#include "game/world/callbacks_component.h"
#include "game/world/charge_attack.h"
#include "game/world/chute_leech_ai.h"
#include "game/world/fleech_swarm.h"
#include "game/behavior/swarm_behaviors.h"
#include "game/world/collision_component.h"
#include "game/world/component.h"
#include "game/world/continuous_drool.h"
#include "game/world/fire_component.h"
#include "game/world/gun_component.h"
#include "game/world/gunzoo.h"
#include "game/world/hazardous_pool.h"
#include "game/world/input_component.h"
#include "game/world/faction_component.h"
#include "game/world/fx_component.h"
#include "game/world/inventory_component.h"
#include "game/world/menu_animation.h"
#include "game/world/model_component.h"
#include "game/world/phase_drift.h"
#include "game/world/pickable_component.h"
#include "game/world/placed_sound.h"
#include "game/world/player_info.h"
#include "game/world/player_life.h"
#include "game/world/player_movement.h"
#include "game/world/power_up_life.h"
#include "game/world/projectile_movement.h"
#include "game/world/ramulken_ai.h"
#include "game/world/recharge_components.h"
#include "game/world/samus_model.h"
#include "game/world/samus_movement.h"
#include "game/world/save_station_component.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/dna_seal.h"
#include "game/world/door_life.h"
#include "game/world/door_shield_life.h"
#include "game/world/drop_component.h"
#include "game/world/dummy_movement.h"
#include "game/world/elevator_component.h"
#include "game/world/enemy_life.h"
#include "game/world/frozen_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_electric_pulse.h"
#include "game/world/gamma_movement.h"
#include "game/world/gamma_valve.h"
#include "game/world/glowfly_ai.h"
#include "game/world/glowfly_parts.h"
#include "game/world/grab_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity.h"
#include "game/world/item_life.h"
#include "game/world/life_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/special_energy_component.h"
#include "game/world/shock_wave.h"
#include "game/world/ship_recharge_component.h"
#include "game/world/smart_object.h"
#include "game/world/start_point.h"
#include "game/world/swarm_attack.h"
#include "game/world/swarm_controller.h"
#include "game/world/scene_model_animation.h"
#include "game/world/teleporter_component.h"
#include "game/world/trigger_component.h"
#include "game/world/trail_attack.h"
#include "game/world/tsumuri_ai.h"
#include "game/world/tutorial_component.h"
#include "game/world/unused_parts.h"
#include "game/world/usable_component.h"
#include "game/world/wallfire_ai.h"
#include "game/world/wallfire_ball.h"
#include "game/world/wallfire_ball_ai.h"
#include "game/world/return_area.h"
#include "game/world/robot_ai.h"
#include "game/world/persistence_component.h"
#include "game/world/omega_ai.h"
#include "game/world/ridley_ai.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_movement.h"

namespace msr {

std::span<CClass* const> all_classes() {
    static constexpr CClass* kClasses[] = {
        &game::CTunableMusicVolume::s_class,
        &game::CTunableSubAreaManager::s_class,
        &game::CCameraComponent::s_class,
        &game::Reverb::s_class,
        &game::SoundModifiers::s_class,
        &game::CAIBaseState::s_class,
        &game::CAIInitialState::s_class,
        &game::CAnimatedNode::s_class,
        &game::CAnimTreeControl::s_class,
        &game::CAnimTreeElement::s_class,
        &game::CAnimTreeNode::s_class,
        &game::CBoneControl::s_class,
        &game::CNodeFilterNode::s_class,
        &game::CSamusBaseAnimationNode::s_class,
        &game::CLookAtPosControl::s_class,
        &game::CSimpleSkeletalAnimationNode::s_class,
        &game::CSkeletalAnimationNode::s_class,
        &game::CSkeletalMultiAnimation::s_class,
        &game::CAbilityComponent::s_class,
        &game::CTunableAbilityComponent::s_class,
        &game::CTunableAbilityEnergyShield::s_class,
        &game::CTunableAbilityEnergyWave::s_class,
        &game::CTunableAbilityPhaseDisplacement::s_class,
        &game::CTunableAbilityScanningPulse::s_class,
        &game::CCharClassAbilityComponent::s_class,
        &game::CPhaseDisplacementComponent::s_class,
        &game::CADNCameraCtrl::s_class,
        &game::CADNMovementComponent::s_class,
        &game::CTunableADNComponent::s_class,
        &game::CADNScannerUserComponent::s_class,
        &game::CTunableADNScannerUserComponent::s_class,
        &game::CAimComponent::s_class,
        &game::CTunableAim::s_class,
        &game::CCharClassAimComponent::s_class,
        &game::CAttack::s_class,
        &game::CAerialRammingAttack::s_class,
        &game::CCharClassAerialRammingAttack::s_class,
        &game::CCharClassAttack::s_class,
        &game::CCharClassChargeAttack::s_class,
        &game::CCharClassElectrifyFloorAttack::s_class,
        &game::CCharClassFinishInLimitsAttack::s_class,
        &game::CCharClassInitSelectorAttack::s_class,
        &game::CCharClassRamAttack::s_class,
        &game::CCharClassTrailAttack::s_class,
        &game::CCharClassTripleChargeAttack::s_class,
        &game::CChargeAttack::s_class,
        &game::CElectrifyFloorAttack::s_class,
        &game::CFinishInLimitsAttack::s_class,
        &game::CInitSelectorAttack::s_class,
        &game::CRamAttack::s_class,
        &game::CAttackPreset::s_class,
        &game::CAttackPreset_Default::s_class,
        &game::CTimedAttack::s_class,
        &game::CTrailAttack::s_class,
        &game::CTripleChargeAttack::s_class,
        &game::CBehaviorTreeAIComponent::s_class,
        &game::CSetAnimAction::s_class,
        &game::CSetAnimationForImpact::s_class,
        &game::CSetCrazyEndAnimAction::s_class,
        &game::CSetElectrifiedEndAnimAction::s_class,
        &game::CSetEndAnimAction::s_class,
        &game::CAttackAction::s_class,
        &game::CDebugAttackAction::s_class,
        &game::CMultiplyBlackboardValueAction::s_class,
        &game::CStoreBoolInBlcAction::s_class,
        &game::CStorePosInBlcAction::s_class,
        &game::CStoreStringInBlcAction::s_class,
        &game::CCheckCancelAttackOrderAction::s_class,
        &game::CDoNothingAction::s_class,
        &game::CParticleEnableEmission::s_class,
        &game::CSetFXAction::s_class,
        &game::CChaseTargetAction::s_class,
        &game::CFollowIdlePathAction::s_class,
        &game::CFollowInPathAction::s_class,
        &game::CFollowPathAction::s_class,
        &game::CFollowTargetAction::s_class,
        &game::CGotoAction::s_class,
        &game::CGotoBlcPosAction::s_class,
        &game::CGotoEndOfPathAction::s_class,
        &game::CGotoFarthestPathSideFromPlayer::s_class,
        &game::CGotoMiddleOfPathAction::s_class,
        &game::CGotoSideAction::s_class,
        &game::CGotoSpawnPointAction::s_class,
        &game::CGotoTargetAction::s_class,
        &game::CPatrolBlcPosAction::s_class,
        &game::CReturnToPathAction::s_class,
        &game::CSpeedModifierAction::s_class,
        &game::CIdleAction::s_class,
        &game::CSetPathLimitAction::s_class,
        &game::CLogAction::s_class,
        &game::CTurnAction::s_class,
        &game::CWaitForDistanceAction::s_class,
        &game::CGenerateNavigablePathAction::s_class,
        &game::CRotateToPlayer::s_class,
        &game::CSetRotationAction::s_class,
        &game::CSetWantsEnabledAction::s_class,
        &game::CAutoadSetTargetDetected::s_class,
        &game::CAutoadStalkTarget::s_class,
        &game::CBabyHatchlingChangeSnap::s_class,
        &game::CBabyHatchlingDestroyTargetBlock::s_class,
        &game::CBabyHatchlingFollowAction::s_class,
        &game::CBabyHatchlingLockTargetBlock::s_class,
        &game::CBabyHatchlingNavigateToTargetBlock::s_class,
        &game::CBabyHatchlingOnUseAction::s_class,
        &game::CBabyHatchlingSamusShipAction::s_class,
        &game::CBabyHatchlingTeleportOutOfFrustum::s_class,
        &game::CCheckDamageAndTurnAction::s_class,
        &game::CFleechSwarmDamageAction::s_class,
        &game::CForceRelaxWhenTargetIsClose::s_class,
        &game::CGunzooFollowPathAction::s_class,
        &game::CSetWallfireFrequency::s_class,
        &game::CTurnWhenImpacted::s_class,
        &game::CWaitAction::s_class,
        &game::CWaitRandomAction::s_class,
        &game::CBaseAction::s_class,
        &game::CBaseCondition::s_class,
        &game::CBehavior::s_class,
        &game::CComposite::s_class,
        &game::CCurrentActionCondition::s_class,
        &game::CHasTrackAtCondition::s_class,
        &game::CCanAttackCondition::s_class,
        &game::CHasAttackOrderCondition::s_class,
        &game::CBoolCondition::s_class,
        &game::CDistanceInPathCondition::s_class,
        &game::CFloatCondition::s_class,
        &game::CHasSpaceInPathCondition::s_class,
        &game::CIsInCombatCondition::s_class,
        &game::CIsInsideSpawnPointShapeCondition::s_class,
        &game::CIsMarkedToDelete::s_class,
        &game::CPosOnPathCondition::s_class,
        &game::CRandomCondition::s_class,
        &game::CBabyHatchlingDistanceToTargetPointLessThan::s_class,
        &game::CBabyHatchlingHasTargetBlock::s_class,
        &game::CBabyHatchlingIsSamusUsingCondition::s_class,
        &game::CCanDoAcidDroolCondition::s_class,
        &game::CCanMetroidAttackCondition::s_class,
        &game::CGlowflyShouldEnterBurrowCondition::s_class,
        &game::CIsAcidDroolInsidePathCondition::s_class,
        &game::CIsNewHomeEstablished::s_class,
        &game::CTimeNotInFrustumMoreThan::s_class,
        &game::CTimeNotInLOSMoreThan::s_class,
        &game::CIsAIIgnored::s_class,
        &game::CIsAttacking::s_class,
        &game::CIsDead::s_class,
        &game::CIsElectrified::s_class,
        &game::CIsFrozen::s_class,
        &game::CIsGrappled::s_class,
        &game::CIsInGrab::s_class,
        &game::CIsNavPathRegenerated::s_class,
        &game::CTimeBetweenImpactsGreaterThan::s_class,
        &game::CElectrifiedTimeLeftLessEqualsThan::s_class,
        &game::CWasImpacted::s_class,
        &game::CStringEqualsCondition::s_class,
        &game::CDoDamageToTargetRecievedCondition::s_class,
        &game::CEntityExistsCondition::s_class,
        &game::CIsEntityInFrustum::s_class,
        &game::CIsPlayerInWater::s_class,
        &game::CIsTargetInFront::s_class,
        &game::CIsTargetInLOSCondition::s_class,
        &game::CIsTargetInsideSpawnPointShapeCondition::s_class,
        &game::CIsTargetOnAirCondition::s_class,
        &game::CIsTargetOnLeftCondition::s_class,
        &game::CIsTargetReachableCondition::s_class,
        &game::CIsTargetUnderPathCondition::s_class,
        &game::CTargetDetectedCondition::s_class,
        &game::CTargetDistanceBoxCondition::s_class,
        &game::CTargetDistanceCondition::s_class,
        &game::CDecorator::s_class,
        &game::CRepeat::s_class,
        &game::CRepeatIfFailed::s_class,
        &game::CRepeatIfSuccess::s_class,
        &game::CSuppressDecorator::s_class,
        &game::CParallel::s_class,
        &game::CSelector::s_class,
        &game::CSequence::s_class,
        &game::CBehaviorTree::s_class,
        &game::CBossAIComponent::s_class,
        &game::CAlphaAerialRammingAttack::s_class,
        &game::CAlphaElectricMinesAttack::s_class,
        &game::CAlphaGiantElectricMineAttack::s_class,
        &game::CAlphaSingleElectricMinesAttack::s_class,
        &game::CBaseAlphaElectricMinesAttack::s_class,
        &game::CAlphaTripleAerialRammingAttack::s_class,
        &game::CBaseAlphaGiantElectricMineAttack::s_class,
        &game::CCharClassAlphaElectricMinesAttack::s_class,
        &game::CCharClassAlphaGiantElectricMineAttack::s_class,
        &game::CCharClassAlphaSingleElectricMinesAttack::s_class,
        &game::CCharClassAlphaTripleAerialRammingAttack::s_class,
        &game::CCharClassBaseAlphaElectricMinesAttack::s_class,
        &game::CCharClassBaseAlphaGiantElectricMineAttack::s_class,
        &game::CAlphaCheckMultiLayerChangeAction::s_class,
        &game::CAlphaHasMultiLayerArenaCondition::s_class,
        &game::CAlphaAIComponent::s_class,
        &game::CBaseAlphaAIComponent::s_class,
        &game::CCharClassAlphaAIComponent::s_class,
        &game::CTunableCharClassAlphaAIComponent::s_class,
        &game::CTunableCharClassAlphaEvolvedAIComponent::s_class,
        &game::CCharClassBaseAlphaAIComponent::s_class,
        &game::CArachnusBallJumpAttack::s_class,
        &game::CArachnusBallRamAttack::s_class,
        &game::CArachnusBallStompAttack::s_class,
        &game::CCharClassArachnusBallJumpAttack::s_class,
        &game::CCharClassArachnusBallRamAttack::s_class,
        &game::CCharClassArachnusBallStompAttack::s_class,
        &game::CArachnusBallChaseTargetAction::s_class,
        &game::CArachnusBallAIComponent::s_class,
        &game::CArachnusBallMovement::s_class,
        &game::CCharClassArachnusBallAIComponent::s_class,
        &game::CArachnusEnergyWaveAttack::s_class,
        &game::CArachnusFireSplashAttack::s_class,
        &game::CArachnusStompAttack::s_class,
        &game::CCharClassArachnusEnergyWaveAttack::s_class,
        &game::CCharClassArachnusFireSplashAttack::s_class,
        &game::CCharClassArachnusStompAttack::s_class,
        &game::CArachnusChaseTargetAction::s_class,
        &game::CArachnusAIComponent::s_class,
        &game::CCharClassArachnusAIComponent::s_class,
        &game::CAutoadBlackAIComponent::s_class,
        &game::CCharClassAutoadBlackAIComponent::s_class,
        &game::CAutoadShockwaveAttack::s_class,
        &game::CCharClassAutoadShockwaveAttack::s_class,
        &game::CAutoadAIComponent::s_class,
        &game::CCharClassAutoadAIComponent::s_class,
        &game::CAutrackBlackAIComponent::s_class,
        &game::CCharClassAutrackBlackAIComponent::s_class,
        &game::CAutrackEnergyShotAttack::s_class,
        &game::CCharClassAutrackEnergyShotAttack::s_class,
        &game::CAutrackAIComponent::s_class,
        &game::CCharClassAutrackAIComponent::s_class,
        &game::CBabyHatchlingAIComponent::s_class,
        &game::CBabyHatchlingCreationComponent::s_class,
        &game::CBabyHatchlingMovement::s_class,
        &game::CCharClassBabyHatchlingAIComponent::s_class,
        &game::CBlobThrowerSwarmAttack::s_class,
        &game::CCharClassBlobThrowerSwarmAttack::s_class,
        &game::CBlobThrowerAIComponent::s_class,
        &game::CCharClassBlobThrowerAIComponent::s_class,
        &game::CBlockingPlantAIComponent::s_class,
        &game::CCharClassBlockingPlantAIComponent::s_class,
        &game::CTunableCharClassAIComponent::s_class,
        &game::CCharClassAIComponent::s_class,
        &game::CCharClassBehaviorTreeAIComponent::s_class,
        &game::CCharClassBossAIComponent::s_class,
        &game::CCharClassDummyAIComponent::s_class,
        &game::CCharClassRobotAIComponent::s_class,
        &game::CCharClassChuteLeechAIComponent::s_class,
        &game::CChuteLeechAIComponent::s_class,
        &game::CCharClassDrivelStrongerAcidBombAttack::s_class,
        &game::CDrivelStrongerAcidBombAttack::s_class,
        &game::CCharClassDrivelStrongerAIComponent::s_class,
        &game::CDrivelStrongerAIComponent::s_class,
        &game::CCharClassDrivelAcidBombAttack::s_class,
        &game::CDrivelAcidBombAttack::s_class,
        &game::CCharClassDrivelAIComponent::s_class,
        &game::CDrivelAIComponent::s_class,
        &game::CCharClassFleechSwarmAIComponent::s_class,
        &game::CCharClassFleechSwarmMovement::s_class,
        &game::CFleechSwarmAIComponent::s_class,
        &game::CFleechSwarmSound::s_class,
        &game::CFleechSwarmEffectsComponent::s_class,
        &game::CFleechSwarmEffectsSound::s_class,
        &game::CFleechSwarmMovement::s_class,
        &game::CFleechSwarmNavigationComponent::s_class,
        &game::CCharClassGammaAttack::s_class,
        &game::CCharClassGammaClimbAttack::s_class,
        &game::CCharClassGammaElectricDischargeAirAttack::s_class,
        &game::CCharClassGammaElectricDischargeAttack::s_class,
        &game::CCharClassGammaElectricDischargeTargetedAttack::s_class,
        &game::CCharClassGammaElectricMinesAttack::s_class,
        &game::CCharClassGammaElectricPulseAttack::s_class,
        &game::CCharClassGammaElectrifyAttack::s_class,
        &game::CCharClassGammaGiantElectricMineAttack::s_class,
        &game::CCharClassGammaLandingAttack::s_class,
        &game::CCharClassGammaStingAttack::s_class,
        &game::CCharClassGammaTakeOffAttack::s_class,
        &game::CCharClassGammaUnblockeableStingAttack::s_class,
        &game::CGammaAttack::s_class,
        &game::CGammaAerialRammingAttack::s_class,
        &game::CGammaClimbAttack::s_class,
        &game::CGammaElectricDischargeAirAttack::s_class,
        &game::CGammaElectricDischargeAttack::s_class,
        &game::CGammaElectricDischargeTargetedAttack::s_class,
        &game::CGammaElectricMinesAttack::s_class,
        &game::CGammaElectricPulseAttack::s_class,
        &game::CGammaElectrifyAttack::s_class,
        &game::CGammaGiantElectricMineAttack::s_class,
        &game::CGammaLandingAttack::s_class,
        &game::CGammaStingAttack::s_class,
        &game::CGammaTakeOffAttack::s_class,
        &game::CGammaUnblockeableStingAttack::s_class,
        &game::CGammaChaseTargetAction::s_class,
        &game::CGammaFleeAction::s_class,
        &game::CGammaGotoValveAction::s_class,
        &game::CGammaWantsUnfrozenAction::s_class,
        &game::CGammaIsFrozenCondition::s_class,
        &game::CGammaWantsFleeCondition::s_class,
        &game::CGammaWantsGotoValveCondition::s_class,
        &game::CCharClassGammaAIComponent::s_class,
        &game::CTunableCharClassGammaAIComponent::s_class,
        &game::CTunableCharClassGammaEvolvedAIComponent::s_class,
        &game::CCharClassGammaMovement::s_class,
        &game::CGammaAIComponent::s_class,
        &game::CGammaAttackComponent::s_class,
        &game::CGammaMovement::s_class,
        &game::CCharClassGawronKamikazeFlightAttack::s_class,
        &game::CGawronKamikazeFlightAttack::s_class,
        &game::CCharClassGawronAIComponent::s_class,
        &game::CGawronAIComponent::s_class,
        &game::CCharClassGlowflyExplodeAttack::s_class,
        &game::CGlowflyExplodeAttack::s_class,
        &game::CCharClassGlowflyAIComponent::s_class,
        &game::CCharClassGlowflyMovementComponent::s_class,
        &game::CGlowflyAIComponent::s_class,
        &game::CGlowflyAnimationComponent::s_class,
        &game::CGlowflyFrozenComponent::s_class,
        &game::CGlowflyMovementComponent::s_class,
        &game::CGlowflyPuzzleAIComponent::s_class,
        &game::CCharClassGravittAdamantAIComponent::s_class,
        &game::CGravittAdamantAIComponent::s_class,
        &game::CCharClassGravittClawAttack::s_class,
        &game::CGravittClawAttack::s_class,
        &game::CCharClassGravittAIComponent::s_class,
        &game::CGravittAIComponent::s_class,
        &game::CCharClassGulluggDiveAttack::s_class,
        &game::CGulluggDiveAttack::s_class,
        &game::CCharClassGulluggAIComponent::s_class,
        &game::CGulluggAIComponent::s_class,
        &game::CGulluggMovement::s_class,
        &game::CCharClassGunzooLaserAttack::s_class,
        &game::CGunzooLaserAttack::s_class,
        &game::CCharClassGunzooAIComponent::s_class,
        &game::CGunzooAIComponent::s_class,
        &game::CGunzooMovement::s_class,
        &game::CCharClassHalzynStompAttack::s_class,
        &game::CHalzynStompAttack::s_class,
        &game::CCharClassHalzynAIComponent::s_class,
        &game::CHalzynAIComponent::s_class,
        &game::CCharClassHornoadRabidJumpAttack::s_class,
        &game::CCharClassHornoadSpitAttack::s_class,
        &game::CHornoadRabidJumpAttack::s_class,
        &game::CHornoadSpitAttack::s_class,
        &game::CCharClassHornoadAIComponent::s_class,
        &game::CCharClassHornoadStrongerAIComponent::s_class,
        &game::CHornoadAIComponent::s_class,
        &game::CHornoadStrongerAIComponent::s_class,
        &game::CCharClassManicMinerBotHiddenMovement::s_class,
        &game::CManicMinerBotHiddenMovement::s_class,
        &game::CTunableManicMinerBotHiddenMovement::s_class,
        &game::CCharClassManicMinerBotAbsorptionVortexAttack::s_class,
        &game::CCharClassManicMinerBotCrushingDrillsAttack::s_class,
        &game::CCharClassManicMinerBotLaserAttack::s_class,
        &game::CCharClassManicMinerBotMultiplePiercingLaserAttack::s_class,
        &game::CCharClassManicMinerBotRockThrowingAttack::s_class,
        &game::CCharClassManicMinerBotRotatingDrillsAttack::s_class,
        &game::CCharClassManicMinerBotRotatingLaserAttack::s_class,
        &game::CCharClassManicMinerBotWhippingDrillsAttack::s_class,
        &game::CManicMinerBotAbsorptionVortexAttack::s_class,
        &game::CManicMinerBotCrushingDrillsAttack::s_class,
        &game::CManicMinerBotLaserAttack::s_class,
        &game::CManicMinerBotMultiplePiercingLaserAttack::s_class,
        &game::CManicMinerBotRockThrowingAttack::s_class,
        &game::CManicMinerBotRotatingDrillsAttack::s_class,
        &game::CManicMinerBotRotatingLaserAttack::s_class,
        &game::CManicMinerBotWhippingDrillsAttack::s_class,
        &game::CCharClassManicMinerBotAIComponent::s_class,
        &game::CTunableCharClassManicMinerBotAIComponent::s_class,
        &game::CManicMinerBotAIComponent::s_class,
        &game::CManicMinerBotAttackComponent::s_class,
        &game::CCharClassMetroidAIComponent::s_class,
        &game::CTunableCharClassMetroidAIComponent::s_class,
        &game::CMetroidAIComponent::s_class,
        &game::CCharClassMoheekAIComponent::s_class,
        &game::CMoheekAIComponent::s_class,
        &game::CMoheekElectricAttack::s_class,
        &game::CMoheekAttackComponent::s_class,
        &game::CCharClassMotoStrongerAIComponent::s_class,
        &game::CMotoStrongerAIComponent::s_class,
        &game::CCharClassMotoAIComponent::s_class,
        &game::CMotoAIComponent::s_class,
        &game::CCharClassOmegaBiteAttack::s_class,
        &game::CCharClassOmegaClawAttack::s_class,
        &game::CCharClassOmegaCrushingJumpAttack::s_class,
        &game::CCharClassOmegaPlasmaArcAttack::s_class,
        &game::CCharClassOmegaPlasmaPoolAttack::s_class,
        &game::CCharClassOmegaPlasmaStreamAttack::s_class,
        &game::CCharClassOmegaStalactiteWaveAttack::s_class,
        &game::CCharClassOmegaTailAttack::s_class,
        &game::COmegaBiteAttack::s_class,
        &game::COmegaClawAttack::s_class,
        &game::COmegaCrushingJumpAttack::s_class,
        &game::COmegaPlasmaArcAttack::s_class,
        &game::COmegaPlasmaFrontAttack::s_class,
        &game::COmegaPlasmaPoolAttack::s_class,
        &game::COmegaPlasmaStreamAttack::s_class,
        &game::COmegaStalactiteWaveAttack::s_class,
        &game::COmegaTailAttack::s_class,
        &game::COmegaDodgePowerBombAction::s_class,
        &game::COmegaCanDodgePowerBombCondition::s_class,
        &game::CCharClassOmegaAIComponent::s_class,
        &game::CTunableCharClassOmegaAIComponent::s_class,
        &game::CTunableCharClassOmegaEvolvedAIComponent::s_class,
        &game::COmegaAIComponent::s_class,
        &game::COmegaAttackComponent::s_class,
        &game::CCharClassQueenAttack::s_class,
        &game::CCharClassQueenCrushingAttack::s_class,
        &game::CCharClassQueenNothingAttack::s_class,
        &game::CCharClassQueenPlasmaArcAttack::s_class,
        &game::CCharClassQueenPlasmaBallsAttack::s_class,
        &game::CCharClassQueenRoarAttack::s_class,
        &game::CCharClassQueenShakingJumpAttack::s_class,
        &game::CCharClassQueenShortAssaultAttack::s_class,
        &game::CCharClassQueenWalkBackAttack::s_class,
        &game::CCharClassQueenWalkFrontAttack::s_class,
        &game::CQueenAttack::s_class,
        &game::CQueenCrushingAttack::s_class,
        &game::CQueenNothingAttack::s_class,
        &game::CQueenPlasmaArcAttack::s_class,
        &game::CQueenPlasmaBallsAttack::s_class,
        &game::CQueenRoarAttack::s_class,
        &game::CQueenShakingJumpAttack::s_class,
        &game::CQueenShortAssaultAttack::s_class,
        &game::CQueenWalkBackAttack::s_class,
        &game::CQueenWalkFrontAttack::s_class,
        &game::CCharClassQueenAIComponent::s_class,
        &game::CTunableCharClassQueenAIComponent::s_class,
        &game::CQueenCombo::s_class,
        &game::CQueenComboAttack::s_class,
        &game::CQueenAIComponent::s_class,
        &game::CQueenAttackComponent::s_class,
        &game::CCharClassRamulkenRushAttack::s_class,
        &game::CRamulkenRushAttack::s_class,
        &game::CCharClassRamulkenAIComponent::s_class,
        &game::CRamulkenAIComponent::s_class,
        &game::CCharClassRidleyAttack::s_class,
        &game::CCharClassRidleyCircularTailAttack::s_class,
        &game::CCharClassRidleyFireBallsAttack::s_class,
        &game::CCharClassRidleyFireSweepAttack::s_class,
        &game::CCharClassRidleyGrabAttack::s_class,
        &game::CCharClassRidleyLandingAttack::s_class,
        &game::CCharClassRidleyMegaSwipeAttack::s_class,
        &game::CCharClassRidleyStompAttack::s_class,
        &game::CCharClassRidleySwipeAttack::s_class,
        &game::CCharClassRidleyTailPricksAdvancedAttack::s_class,
        &game::CCharClassRidleyTailPricksAttack::s_class,
        &game::CCharClassRidleyTailSweepAttack::s_class,
        &game::CCharClassRidleyTakeOffAttack::s_class,
        &game::CRidleyAttack::s_class,
        &game::CRidleyCircularTailAttack::s_class,
        &game::CRidleyFireBallsAttack::s_class,
        &game::CRidleyFireSweepAttack::s_class,
        &game::CRidleyGrabAttack::s_class,
        &game::CRidleyLandingAttack::s_class,
        &game::CRidleyMegaSwipeAttack::s_class,
        &game::CRidleyStompAttack::s_class,
        &game::CRidleySwipeAttack::s_class,
        &game::CRidleyTailPricksAdvancedAttack::s_class,
        &game::CRidleyTailPricksAttack::s_class,
        &game::CRidleyTailSweepAttack::s_class,
        &game::CRidleyTakeOffAttack::s_class,
        &game::CRidleyChaseTargetAction::s_class,
        &game::CRidleyFlyingChaseTargetAction::s_class,
        &game::CCharClassRidleyAIComponent::s_class,
        &game::CTunableCharClassRidleyAIComponent::s_class,
        &game::CRidleyAIComponent::s_class,
        &game::CRidleyAttackComponent::s_class,
        &game::CCharClassRockIcicleAIComponent::s_class,
        &game::CRockIcicleAIComponent::s_class,
        &game::CRobotAIComponent::s_class,
        &game::CRockIcicleMovement::s_class,
        &game::CCharClassTsumuriAcidDroolAttack::s_class,
        &game::CTsumuriAcidDroolAttack::s_class,
        &game::CTsumuriRamAttack::s_class,
        &game::CCharClassContinuousDroolComponent::s_class,
        &game::CCharClassTsumuriAIComponent::s_class,
        &game::CCharClassTsumuriAttackComponent::s_class,
        &game::CContinuousDroolComponent::s_class,
        &game::CTsumuriAIComponent::s_class,
        &game::CTsumuriAttackComponent::s_class,
        &game::CCharClassWallfireBlackAIComponent::s_class,
        &game::CCharClassWallfireFlameBlackAIComponent::s_class,
        &game::CWallfireBlackAIComponent::s_class,
        &game::CWallfireFlameBlackAIComponent::s_class,
        &game::CCharClassWallfireFireBallAttack::s_class,
        &game::CCharClassWallfireFlameAttack::s_class,
        &game::CWallfireFireBallAttack::s_class,
        &game::CWallfireFlameAttack::s_class,
        &game::CCharClassWallfireAIComponent::s_class,
        &game::CCharClassWallfireFlameAIComponent::s_class,
        &game::CWallfireAIComponent::s_class,
        &game::CWallfireFlameAIComponent::s_class,
        &game::CWallfireFlameAttackComponent::s_class,
        &game::CCharClassZetaBiteAttack::s_class,
        &game::CCharClassZetaBouncingFireAttack::s_class,
        &game::CCharClassZetaCloseFireAttack::s_class,
        &game::CCharClassZetaFireArcAttack::s_class,
        &game::CCharClassZetaGroundFireBurstAttack::s_class,
        &game::CCharClassZetaAttack::s_class,
        &game::CCharClassZetaFireBurstAttack::s_class,
        &game::CCharClassZetaJumpAttack::s_class,
        &game::CZetaAttack::s_class,
        &game::CZetaBiteAttack::s_class,
        &game::CZetaBouncingFireAttack::s_class,
        &game::CZetaCloseFireAttack::s_class,
        &game::CZetaFireArcAttack::s_class,
        &game::CZetaFireBurstAttack::s_class,
        &game::CZetaGroundFireBurstAttack::s_class,
        &game::CZetaJumpAttack::s_class,
        &game::CZetaChaseTargetAction::s_class,
        &game::CZetaClimbDownWallAction::s_class,
        &game::CZetaClimbUpWallAction::s_class,
        &game::CZetaStoreAttackInitPosInBlcAction::s_class,
        &game::CZetaTurnOnWallAction::s_class,
        &game::CZetaWaitForTargetAction::s_class,
        &game::CZetaNumAttacksOnCurrentSurfaceCondition::s_class,
        &game::CZetaTimeWithoutAttackingOnCurrentSurfaceCondition::s_class,
        &game::CZetaIsOnSurfaceTypeCondition::s_class,
        &game::CCharClassZetaAIComponent::s_class,
        &game::CTunableCharClassZetaAIComponent::s_class,
        &game::CTunableCharClassZetaEvolvedAIComponent::s_class,
        &game::CCharClassZetaMovement::s_class,
        &game::CZetaAIComponent::s_class,
        &game::CTunableZetaAIComponent::s_class,
        &game::CZetaMovement::s_class,
        &game::CAINavigationComponent::s_class,
        &game::CCharClassAINavigationComponent::s_class,
        &game::CCharClassGammaValveComponent::s_class,
        &game::CGammaValveComponent::s_class,
        &game::CCharClassManicMinerWallControllerComponent::s_class,
        &game::CManicMinerWallControllerComponent::s_class,
        &game::CAIBehaviorTreeState::s_class,
        &game::CCharClassAnimationComponent::s_class,
        &game::CAreaMusicComponent::s_class,
        &game::CAudioComponent::s_class,
        &game::CBeeSwarmControllerComponent::s_class,
        &game::CBillboardCollisionComponent::s_class,
        &game::CBillboardComponent::s_class,
        &game::CBillboardLifeComponent::s_class,
        &game::CCharClassBeeSwarmControllerComponent::s_class,
        &game::CCharClassBillboardComponent::s_class,
        &game::CCharClassFlockingSwarmControllerComponent::s_class,
        &game::CCharClassSwarmAttackComponent::s_class,
        &game::CCharClassSwarmControllerComponent::s_class,
        &game::CFlockingSwarmControllerComponent::s_class,
        &game::CSwarmAttackComponent::s_class,
        &game::CSwarmControllerComponent::s_class,
        &game::CTunableSwarmDamage::s_class,
        &game::CBombFanComponent::s_class,
        &game::CCharClassBombFanComponent::s_class,
        &game::CBossCameraCtrl::s_class,
        &game::CCameraBoundaryCtrl::s_class,
        &game::CTunableCharClassAttackComponent::s_class,
        &game::CCharClassAttackComponent::s_class,
        &game::CCharClassDummyMovement::s_class,
        &game::CCharClassFXComponent::s_class,
        &game::CCharClassModelUpdaterComponent::s_class,
        &game::CColliderTriggerComponent::s_class,
        &game::CDamageComponent::s_class,
        &game::CDeathCameraCtrl::s_class,
        &game::CTunableDroppable::s_class,
        &game::CCharClassDropComponent::s_class,
        &game::CTunableDropComponent::s_class,
        &game::CDropComponent::s_class,
        &game::CFloorShockWaveComponent::s_class,
        &game::CFleechSwarmSpawnPointComponent::s_class,
        &game::CCharClassFrozenComponent::s_class,
        &game::CTunableFrozenComponent::s_class,
        &game::CFrozenComponent::s_class,
        &game::CCharClassGrappleBeamComponent::s_class,
        &game::CCharClassGrapplePointComponent::s_class,
        &game::CTunableGrappleBeamComponent::s_class,
        &game::CGrappleBeamComponent::s_class,
        &game::CGrapplePointComponent::s_class,
        &game::CBeamGun::s_class,
        &game::CBombGun::s_class,
        &game::CTunableBomb::s_class,
        &game::CFireComponent::s_class,
        &game::CGrappleBeamGun::s_class,
        &game::CTunableGrappleBeamGun::s_class,
        &game::CTunableGun::s_class,
        &game::CGun::s_class,
        &game::CGunComponent::s_class,
        &game::CIceBeamGun::s_class,
        &game::CTunableIceBeam::s_class,
        &game::CMissileBaseGun::s_class,
        &game::CMissileGun::s_class,
        &game::CTunableMissile::s_class,
        &game::CPlasmaBeamGun::s_class,
        &game::CTunablePlasmaBeam::s_class,
        &game::CPowerBeamGun::s_class,
        &game::CTunablePowerBeam::s_class,
        &game::CPowerBombGun::s_class,
        &game::CTunablePowerBomb::s_class,
        &game::CPrimaryGun::s_class,
        &game::CSamusGunComponent::s_class,
        &game::CTunableSamusGunComponent::s_class,
        &game::CSecondaryGun::s_class,
        &game::CSpazerBeamGun::s_class,
        &game::CTunableSpazerBeam::s_class,
        &game::CSuperMissileGun::s_class,
        &game::CTunableSuperMissile::s_class,
        &game::CWaveBeamGun::s_class,
        &game::CTunableWaveBeam::s_class,
        &game::CCollisionComponent::s_class,
        &game::CHazarousPoolComponent::s_class,
        &game::CInputComponent::s_class,
        &game::CBossLifeComponent::s_class,
        &game::CCharClassDoorShieldLifeComponent::s_class,
        &game::CCharClassEnemyLifeComponent::s_class,
        &game::CCharClassItemLifeComponent::s_class,
        &game::CDoorLifeComponent::s_class,
        &game::CTunableDoorLifeComponent::s_class,
        &game::CDoorShieldLifeComponent::s_class,
        &game::CDoorSpazerBeamLifeComponent::s_class,
        &game::CEnemyShieldComponent::s_class,
        &game::CTunableEnemyShield::s_class,
        &game::CItemLifeComponent::s_class,
        &game::CLarvaMetroidLifeComponent::s_class,
        &game::CPowerUpLifeComponent::s_class,
        &game::CManicMinerBotStunCameraCtrl::s_class,
        &game::CMeleeCameraCtrl::s_class,
        &game::CCharClassMenuAnimationChangeComponent::s_class,
        &game::CMenuAnimationChangeComponent::s_class,
        &game::CMetroidCameraCtrl::s_class,
        &game::CMultiModelUpdaterComponent::s_class,
        &game::CSamusModelUpdaterComponent::s_class,
        &game::CMorphBallMovement::s_class,
        &game::CTunableMorphBallMovement::s_class,
        &game::CCharClassEnemyMovement::s_class,
        &game::CTunableCharacterMovement::s_class,
        &game::CCharacterMovement::s_class,
        &game::CCharClassMovementComponent::s_class,
        &game::CSideEnemyMovement::s_class,
        &game::CCharClassPersistenceComponent::s_class,
        &game::CPersistenceComponent::s_class,
        &game::CPickableComponent::s_class,
        &game::CPickableItemComponent::s_class,
        &game::CPickableSpringBallComponent::s_class,
        &game::CPickableSuitComponent::s_class,
        &game::CQueenGrappleCameraCtrl::s_class,
        &game::CRidleyPresetChangeCameraCtrl::s_class,
        &game::CRidleyStormComponent::s_class,
        &game::CSamusMovement::s_class,
        &game::CCharClassSceneModelAnimationComponent::s_class,
        &game::CSceneModelAnimationComponent::s_class,
        &game::CShockWaveComponent::s_class,
        &game::CSmartObjectComponent::s_class,
        &game::CReturnAreaSmartObjectComponent::s_class,
        &game::CTunableUnlockAreaSmartObjectComponent::s_class,
        &game::CWeightActivatedPlatformSmartObjectComponent::s_class,
        &game::CSpecialEnergyComponent::s_class,
        &game::CCharClassSpittleComponent::s_class,
        &game::CSynchronizedBlockCameraCtrl::s_class,
        &game::CTutorialAimingComponent::s_class,
        &game::CTutorialComponent::s_class,
        &game::CTutorialMissileAimingComponent::s_class,
        &game::CTutorialMissileComponent::s_class,
        &game::CAmmoRechargeComponent::s_class,
        &game::CCharClassUsableComponent::s_class,
        &game::CCharClassElevatorUsableComponent::s_class,
        &game::CElevatorUsableComponent::s_class,
        &game::CLifeRechargeComponent::s_class,
        &game::CCharClassMetroidDNAUsableComponent::s_class,
        &game::CMetroidDNAUsableComponent::s_class,
        &game::CCharClassSaveStationUsableComponent::s_class,
        &game::CSaveStationUsableComponent::s_class,
        &game::CCharClassShipRechargeComponent::s_class,
        &game::CShipRechargeComponent::s_class,
        &game::CTeleporterUsableComponent::s_class,
        &game::CUsableComponent::s_class,
        &game::CAlphaElectricMineMovement::s_class,
        &game::CCharClassAlphaElectricMineMovement::s_class,
        &game::CAlphaGiantElectricMineMovement::s_class,
        &game::CCharClassAlphaGiantElectricMineMovement::s_class,
        &game::CArachnusEnergyWaveMovement::s_class,
        &game::CArachnusFireSplash::s_class,
        &game::CCharClassArachnusFireSplash::s_class,
        &game::CBombMovement::s_class,
        &game::CBombQueenMovement::s_class,
        &game::CPowerBombQueenMovement::s_class,
        &game::CPowerBombMovement::s_class,
        &game::CCharClassWeaponMovement::s_class,
        &game::CCharClassDrivelStrongAcidBombMovement::s_class,
        &game::CDrivelStrongAcidBombMovement::s_class,
        &game::CEnergyWaveMovement::s_class,
        &game::CEnergyWaveQueenMovement::s_class,
        &game::CGammaElectricPulse::s_class,
        &game::CCharClassHornoadSpit::s_class,
        &game::CHornoadSpit::s_class,
        &game::CCharClassManicMinerBotLaserComponent::s_class,
        &game::CManicMinerBotLaserComponent::s_class,
        &game::CCharClassManicMinerBotRockMovement::s_class,
        &game::CManicMinerBotRockMovement::s_class,
        &game::CMissileMovement::s_class,
        &game::CSuperMissileMovement::s_class,
        &game::CCharClassProjectileMovement::s_class,
        &game::CHomingMovement::s_class,
        &game::CProjectileMovement::s_class,
        &game::CQueenPlasmaArcAttackComponent::s_class,
        &game::CQueenPlasmaArcCollision::s_class,
        &game::CQueenPlasmaArcComponent::s_class,
        &game::CCharClassQueenPlasmaBalls::s_class,
        &game::CQueenPlasmaBalls::s_class,
        &game::CCharClassRidleyFireBallMovement::s_class,
        &game::CRidleyFireBallMovement::s_class,
        &game::CCharClassRidleyFireSweepBallMovement::s_class,
        &game::CRidleyFireSweepBallMovement::s_class,
        &game::CStalactiteMovement::s_class,
        &game::CTrailCollision::s_class,
        &game::CTsumuriAcidDroolCollision::s_class,
        &game::CCharClassWallfireFireBall::s_class,
        &game::CWallfireFireBall::s_class,
        &game::CWeaponMovement::s_class,
        &game::CCharClassZetaFireBallMovement::s_class,
        &game::CZetaFireBallMovement::s_class,
        &game::CIngameMenu::s_class,
        &game::CLowerScreenMenu::s_class,
        &game::CTunableMetroidRadar::s_class,
        &game::CTunableMinimapScenario::s_class,
        &game::CText::s_class,
        &game::CCharClassCollisionComponent::s_class,
        &game::CCharClassGrabComponent::s_class,
        &game::CShapeEditorTunables::s_class,
        &game::CEntity::s_class,
        &game::CTunableDroppableBillboard::s_class,
        &game::CTunableHusks::s_class,
        &game::CPlayerInfo::s_class,
        &game::CTunableReserveTanks::s_class,
        &game::CTunable::s_class,
        &CTypedObject::s_class,
        &game::CLogicCamera::s_class,
        &game::CTunableCutscene::s_class,
        &game::CComponent::s_class,
        &game::CDummyMovement::s_class,
        &game::CEnemyMovement::s_class,
        &game::CFakePhysicsMovement::s_class,
        &game::CMovementComponent::s_class,
        &game::CTunablePlayerMovement::s_class,
        &game::CPlayerMovement::s_class,
        &game::CAnimatedCameraCtrl::s_class,
        &game::CCameraCtrl::s_class,
        &game::CCameraFX::s_class,
        &game::CCameraFX_CrossShake::s_class,
        &game::CCameraFX_MotionShake::s_class,
        &game::CCameraFX_RandShake::s_class,
        &game::CCameraFX_RotationShake::s_class,
        &game::CCameraFX_Shake::s_class,
        &game::CTriggerComponent::s_class,
        &game::CTunableTriggerComponent::s_class,
        &game::CAIComponent::s_class,
        &game::CAIIdleState::s_class,
        &game::CAIState::s_class,
        &game::CSpawnGroupComponent::s_class,
        &game::CSpawnPointComponent::s_class,
        &game::CAIAttackComponent::s_class,
        &game::CAttackComponent::s_class,
        &game::CFactionComponent::s_class,
        &game::CCallbacksComponent::s_class,
        &game::CScriptComponent::s_class,
        &game::CGrabComponent::s_class,
        &game::CInventoryComponent::s_class,
        &game::CPositionalSoundComponent::s_class,
        &game::CFXComponent::s_class,
        &game::CCharacterLifeComponent::s_class,
        &game::CEnemyLifeComponent::s_class,
        &game::CTunableEnemyLifeComponent::s_class,
        &game::CLifeComponent::s_class,
        &game::CPlayerLifeComponent::s_class,
        &game::CTunablePlayerLifeComponent::s_class,
        &game::CStartPointComponent::s_class,
        &game::CInterpolationComponent::s_class,
        &game::CPlayerInterpolation::s_class,
        &game::CModelUpdaterComponent::s_class,
        &game::CAnimationComponent::s_class,
        &game::CAreaSoundComponent::s_class,
        &game::CTunableCredits::s_class,
        &game::CTunableTeamManager::s_class,
        &game::CCharClass::s_class,
        &game::CCharClassComponent::s_class,
        &game::CDisplayObject::s_class,
        &game::CDisplayObjectContainer::s_class,
        &game::CHUD::s_class,
        &game::CLabel::s_class,
        &game::CSprite::s_class,
        &game::CTunableSamusGrappleMovementState::s_class,
        &game::CTunableArenaManager::s_class,
    };
    return kClasses;
}

namespace {
ClassTable& table() {
    static ClassTable all;
    return all;
}
}  // namespace

// @ 0x0011E3E0. Each class went to the front of the original's list (0x005497AC), so the last comes first.
void build_classes() {
    const std::span<CClass* const> classes = all_classes();
    for (size_t i = classes.size(); i-- > 0;) {
        classes[i]->build();
        table().add(classes[i]);
    }
}

const ClassTable& class_table() { return table(); }

}  // namespace msr
