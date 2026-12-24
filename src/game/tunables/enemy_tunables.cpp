#include "game/tunables/enemy_tunables.h"

namespace msr::game {

constinit CClass CTunableCharClassAIComponent::s_class =
    a_tunable<CTunableCharClassAIComponent>("CTunableCharClassAIComponent");
CTunableCharClassAIComponent CTunableCharClassAIComponent::s_tunable;
// @ 0x00392A68
void CTunableCharClassAIComponent::declare(Declare<CTunableCharClassAIComponent>& d) {
    using C = CTunableCharClassAIComponent;
    d.field<&C::alpha_newborn>("m_fLifeAlphaNewborn", 700.0f);
    d.field<&C::alpha>("m_fLifeAlpha", 1500.0f);
    d.field<&C::alpha_evolved>("m_fLifeAlphaEvolved", 2500.0f);
    d.field<&C::arachnus>("m_fLifeArachnus", 3000.0f);
    d.field<&C::arachnus_ball>("m_fLifeArachnusBall", 1.0f);
    d.field<&C::autoad>("m_fLifeAutoad", 1200.0f);
    d.field<&C::autoad_black>("m_fLifeAutoadBlack", 6000.0f);
    d.field<&C::autrack>("m_fLifeAutrack", 3000.0f);
    d.field<&C::autrack_black>("m_fLifeAutrackBlack", 15000.0f);
    d.field<&C::baby_hatchling>("m_fLifeBabyHatchling", 1.0f);
    d.field<&C::blob_thrower>("m_fLifeBlobThrower", 100.0f);
    d.field<&C::chute_leech>("m_fLifeChuteLeech", 20.0f);
    d.field<&C::drivel>("m_fLifeDrivel", 300.0f);
    d.field<&C::drivel_stronger>("m_fLifeDrivelStronger", 450.0f);
    d.field<&C::fleech_swarm>("m_fLifeFleechSwarm", 1.0f);
    d.field<&C::gamma>("m_fLifeGamma", 2000.0f);
    d.field<&C::gamma_evolved>("m_fLifeGammaEvolved", 2000.0f);
    d.field<&C::gawron>("m_fLifeGawron", 20.0f);
    d.field<&C::glow_fly>("m_fLifeGlowFly", 300.0f);
    d.field<&C::glow_fly_puzzle>("m_fLifeGlowFlyPuzzle", 20.0f);
    d.field<&C::gravitt>("m_fLifeGravitt", 250.0f);
    d.field<&C::gravitt_adamant>("m_fLifeGravittAdamant", 2500.0f);
    d.field<&C::gullugg>("m_fLifeGullugg", 75.0f);
    d.field<&C::gullugg_stronger>("m_fLifeGulluggStronger", 75.0f);
    d.field<&C::gullugg_electric>("m_fLifeGulluggElectric", 75.0f);
    d.field<&C::gunzoo>("m_fLifeGunzoo", 150.0f);
    d.field<&C::halzyn>("m_fLifeHalzyn", 150.0f);
    d.field<&C::hornoad>("m_fLifeHornoad", 100.0f);
    d.field<&C::hornoad_stronger>("m_fLifeHornoadStronger", 200.0f);
    d.field<&C::manic_miner_bot>("m_fLifeManicMinerBot", 10000.0f);
    d.field<&C::manic_miner_bot_hidden>("m_fLifeManicMinerBotHidden", 1.0f);
    d.field<&C::metroid>("m_fLifeMetroid", 700.0f);
    d.field<&C::moheek>("m_fLifeMoheek", 150.0f);
    d.field<&C::moheek_wall>("m_fLifeMoheekWall", 75.0f);
    d.field<&C::moto>("m_fLifeMoto", 200.0f);
    d.field<&C::moto_stronger>("m_fLifeMotoStronger", 400.0f);
    d.field<&C::omega>("m_fLifeOmega", 4000.0f);
    d.field<&C::omega_evolved>("m_fLifeOmegaEvolved", 4000.0f);
    d.field<&C::queen>("m_fLifeQueen", 25000.0f);
    d.field<&C::ramulken>("m_fLifeRamulken", 125.0f);
    d.field<&C::ramulken_stronger>("m_fLifeRamulkenStronger", 125.0f);
    d.field<&C::ridley>("m_fLifeRidley", 6000.0f);
    d.field<&C::rock_icicle>("m_fLifeRockIcicle", 20.0f);
    d.field<&C::tsumuri>("m_fLifeTsumuri", 250.0f);
    d.field<&C::tsumuri_alternative>("m_fLifeTsumuriAlternative", 250.0f);
    d.field<&C::wall_fire_ball>("m_fLifeWallFireBall", 1300.0f);
    d.field<&C::wall_fire_ball_black>("m_fLifeWallFireBallBlack", 1300.0f);
    d.field<&C::wall_fire_flame>("m_fLifeWallFireFlame", 600.0f);
    d.field<&C::wall_fire_flame_black>("m_fLifeWallFireFlameBlack", 600.0f);
    d.field<&C::zeta>("m_fLifeZeta", 3000.0f);
    d.field<&C::zeta_evolved>("m_fLifeZetaEvolved", 3000.0f);
    d.field<&C::blocking_plant>("m_fLifeBlockingPlant", 1200.0f);
}

constinit CClass CTunableCharClassAttackComponent::s_class =
    a_tunable<CTunableCharClassAttackComponent>("CTunableCharClassAttackComponent");
CTunableCharClassAttackComponent CTunableCharClassAttackComponent::s_tunable;
// @ 0x003CFA10
void CTunableCharClassAttackComponent::declare(Declare<CTunableCharClassAttackComponent>& d) {
    using C = CTunableCharClassAttackComponent;
    d.field<&C::alpha_default>("fDamageAlphaDefault", 40.0f);
    d.field<&C::alpha_aerial_ramming>("fDamageAlphaAerialRamming", 40.0f);
    d.field<&C::alpha_triple_aerial_ramming>("fDamageAlphaTripleAerialRamming", 40.0f);
    d.field<&C::alpha_electric_mine>("fDamageAlphaElectricMine", 60.0f);
    d.field<&C::alpha_evolved_default>("fDamageAlphaEvolvedDefault", 40.0f);
    d.field<&C::alpha_evolved_aerial_ramming>("fDamageAlphaEvolvedAerialRamming", 40.0f);
    d.field<&C::alpha_evolved_triple_aerial_ramming>("fDamageAlphaEvolvedTripleAerialRamming", 40.0f);
    d.field<&C::alpha_evolved_giant_electric_mine>("fDamageAlphaEvolvedGiantElectricMine", 60.0f);
    d.field<&C::alpha_newborn_default>("fDamageAlphaNewbornDefault", 20.0f);
    d.field<&C::alpha_newborn_aerial_ramming>("fDamageAlphaNewbornAerialRamming", 20.0f);
    d.field<&C::alpha_newborn_triple_aerial_ramming>("fDamageAlphaNewbornTripleAerialRamming", 20.0f);
    d.field<&C::alpha_newborn_electric_mine>("fDamageAlphaNewbornElectricMine", 20.0f);
    d.field<&C::arachnus_default>("fDamageArachnusDefault", 50.0f);
    d.field<&C::arachnus_energy_wave>("fDamageArachnusEnergyWave", 50.0f);
    d.field<&C::arachnus_fire_splash>("fDamageArachnusFireSplash", 50.0f);
    d.field<&C::autoad_default>("fDamageAutoadDefault", 10.0f);
    d.field<&C::autoad_shockwave>("fDamageAutoadShockwave", 50.0f);
    d.field<&C::autoad_shockwave_energy>("fDamageSEAutoadShockwave", -1.0f);
    d.field<&C::autoad_disable_time>("fDamageAutoadDisableTime", 5.0f);
    d.field<&C::autoad_black_default>("fDamageAutoadBlackDefault", 10.0f);
    d.field<&C::autoad_black_shockwave>("fDamageAutoadBlackShockwave", 50.0f);
    d.field<&C::autoad_black_shockwave_energy>("fDamageSEAutoadBlackShockwave", -1.0f);
    d.field<&C::autoad_black_disable_time>("fDamageAutoadBlackDisableTime", 5.0f);
    d.field<&C::autrack_default>("fDamageAutrackDefault", 40.0f);
    d.field<&C::autrack_shot>("fDamageAutrackShot", 50.0f);
    d.field<&C::autrack_black_default>("fDamageAutrackBlackDefault", 40.0f);
    d.field<&C::autrack_black_shot>("fDamageAutrackBlackShot", 50.0f);
    d.field<&C::blob_thrower_default>("fDamageBlobThrowerDefault", 50.0f);
    d.field<&C::chute_leech_default>("fDamageChuteLeechDefault", 10.0f);
    d.field<&C::drivel_default>("fDamageDrivelDefault", 25.0f);
    d.field<&C::drivel_acid_bomb>("fDamageDrivelAcidBomb", 30.0f);
    d.field<&C::drivel_stronger_default>("fDamageDrivelStrongerDefault", 50.0f);
    d.field<&C::drivel_stronger_acid_bomb>("fDamageDrivelStrongerAcidBomb", 150.0f);
    d.field<&C::drivel_stronger_acid_drool>("fDamageDrivelStrongerAcidDrool", 150.0f);
    d.field<&C::fleech_swarm_default>("fDamageFleechSwarmDefault", 50.0f);
    d.field<&C::fleech_swarm_rate>("fDamageFleechSwarmRate", 0.5f);
    d.field<&C::bee_swarm_default>("fDamageBeeSwarmDefault", 10.0f);
    d.field<&C::gamma_default>("fDamageGammaDefault", 60.0f);
    d.field<&C::gamma_aerial_ramming>("fDamageGammaAerialRamming", 60.0f);
    d.field<&C::gamma_sting>("fDamageGammaSting", 60.0f);
    d.field<&C::gamma_unblockable_sting>("fDamageGammaUnblockeableSting", 60.0f);
    d.field<&C::gamma_electric_discharge>("fDamageGammaElectricDischarge", 60.0f);
    d.field<&C::gamma_electric_discharge_air>("fDamageGammaElectricDischargeAir", 60.0f);
    d.field<&C::gamma_electrify>("fDamageGammaElectrify", 60.0f);
    d.field<&C::gamma_climb>("fDamageGammaClimb", 60.0f);
    d.field<&C::gamma_electric_pulse>("fDamageGammaElectricPulse", 60.0f);
    d.field<&C::gamma_electric_mine>("fDamageGammaElectricMine", 60.0f);
    d.field<&C::gamma_evolved_default>("fDamageGammaEvolvedDefault", 60.0f);
    d.field<&C::gamma_evolved_aerial_ramming>("fDamageGammaEvolvedAerialRamming", 60.0f);
    d.field<&C::gamma_evolved_sting>("fDamageGammaEvolvedSting", 60.0f);
    d.field<&C::gamma_evolved_unblockable_sting>("fDamageGammaEvolvedUnblockeableSting", 60.0f);
    d.field<&C::gamma_evolved_electric_discharge>("fDamageGammaEvolvedElectricDischarge", 60.0f);
    d.field<&C::gamma_evolved_electric_discharge_air>("fDamageGammaEvolvedElectricDischargeAir", 60.0f);
    d.field<&C::gamma_evolved_electrify>("fDamageGammaEvolvedElectrify", 60.0f);
    d.field<&C::gamma_evolved_climb>("fDamageGammaEvolvedClimb", 60.0f);
    d.field<&C::gamma_evolved_electric_pulse>("fDamageGammaEvolvedElectricPulse", 60.0f);
    d.field<&C::gamma_evolved_giant_electric_mine>("fDamageGammaEvolvedGiantElectricMine", 60.0f);
    d.field<&C::gawron_default>("fDamageGawronDefault", 30.0f);
    d.field<&C::glow_fly_default>("fDamageGlowFlyDefault", 0.0f);
    d.field<&C::glow_fly_explosion>("fDamageGlowFlyExplosion", 140.0f);
    d.field<&C::glow_fly_puzzle_explosion>("fDamageGlowFlyPuzzleExplosion", 270.0f);
    d.field<&C::gravitt_default>("fDamageGravittDefault", 20.0f);
    d.field<&C::gravitt_buried>("fDamageGravittBuried", 35.0f);
    d.field<&C::gravitt_adamant_default>("fDamageGravittAdamantDefault", 20.0f);
    d.field<&C::gravitt_adamant_buried>("fDamageGravittAdamantBuried", 35.0f);
    d.field<&C::gullugg_default>("fDamageGulluggDefault", 10.0f);
    d.field<&C::gullugg_dive>("fDamageGulluggDive", 20.0f);
    d.field<&C::gullugg_stronger_default>("fDamageGulluggStrongerDefault", 10.0f);
    d.field<&C::gullugg_stronger_dive>("fDamageGulluggStrongerDive", 20.0f);
    d.field<&C::gullugg_electric_default>("fDamageGulluggElectricDefault", 10.0f);
    d.field<&C::gullugg_electric_dive>("fDamageGulluggElectricDive", 20.0f);
    d.field<&C::parabite_default>("fDamageParabiteDefault", 10.0f);
    d.field<&C::gunzoo_default>("fDamageGunzooDefault", 10.0f);
    d.field<&C::gunzoo_laser_wall>("fDamageGunzooLaserWall", 50.0f);
    d.field<&C::halzyn_default>("fDamageHalzynDefault", 10.0f);
    d.field<&C::halzyn_stomp_down>("fDamageHalzynStompDown", 25.0f);
    d.field<&C::halzyn_stomp_up>("fDamageHalzynStompUp", 25.0f);
    d.field<&C::hornoad_default>("fDamageHornoadDefault", 15.0f);
    d.field<&C::hornoad_charge>("fDamageHornoadCharge", 20.0f);
    d.field<&C::hornoad_stronger_default>("fDamageHornoadStrongerDefault", 20.0f);
    d.field<&C::hornoad_stronger_charge>("fDamageHornoadStrongerCharge", 20.0f);
    d.field<&C::hornoad_stronger_spit>("fDamageHornoadStrongerSpit", 25.0f);
    d.field<&C::manic_miner_bot_default>("fDamageManicMinerBotDefault", 100.0f);
    d.field<&C::manic_miner_bot_whipping_drills>("fDamageManicMinerBotWhippingDrills", 100.0f);
    d.field<&C::manic_miner_bot_rotating_drills>("fDamageManicMinerBotRotatingDrills", 100.0f);
    d.field<&C::manic_miner_bot_crushing_drills>("fDamageManicMinerBotCrushingDrills", 100.0f);
    d.field<&C::manic_miner_bot_crushing_drills_sonic_wave>("fDamageManicMinerBotCrushingDrillsSonicWave", 100.0f);
    d.field<&C::manic_miner_bot_multiple_piercing_laser>("fDamageManicMinerBotMultiplePiercingLaser", 100.0f);
    d.field<&C::manic_miner_bot_absorption_vortex>("fDamageManicMinerBotAbsorptionVortex", 100.0f);
    d.field<&C::manic_miner_bot_rock>("fDamageManicMinerBotRock", 100.0f);
    d.field<&C::manic_miner_bot_grab>("fDamageManicMinerBotGrab", 100.0f);
    d.field<&C::manic_miner_bot_stun_drills>("fDamageManicMinerBotStunDrills", 100.0f);
    d.field<&C::manic_miner_bot_hidden_default>("fDamageManicMinerBotHiddenDefault", 100000.0f);
    d.field<&C::manic_miner_bot_rotating_laser>("fDamageManicMinerBotRotatingLaser", 100.0f);
    d.field<&C::manic_miner_bot_final_stun>("fDamageManicMinerBotFinalStun", 100.0f);
    d.field<&C::meboid_default>("fDamageMeboidDefault", 10.0f);
    d.field<&C::metroid_default>("fDamageMetroidDefault", 20.0f);
    d.field<&C::moheek_default>("fDamageMoheekDefault", 15.0f);
    d.field<&C::moheek_electrify_floor>("fDamageMoheekElectrifyFloor", 20.0f);
    d.field<&C::moheek_wall_default>("fDamageMoheekWallDefault", 20.0f);
    d.field<&C::moheek_wall_ram>("fDamageMoheekWallRam", 25.0f);
    d.field<&C::moto_default>("fDamageMotoDefault", 20.0f);
    d.field<&C::moto_charge>("fDamageMotoCharge", 35.0f);
    d.field<&C::moto_stronger_default>("fDamageMotoStrongerDefault", 40.0f);
    d.field<&C::moto_stronger_charge>("fDamageMotoStrongerCharge", 55.0f);
    d.field<&C::mumbo_default>("fDamageMumboDefault", 5.0f);
    d.field<&C::omega_default>("fDamageOmegaDefault", 60.0f);
    d.field<&C::omega_bite>("fDamageOmegaBite", 60.0f);
    d.field<&C::omega_claw>("fDamageOmegaClaw", 60.0f);
    d.field<&C::omega_plasma_arc>("fDamageOmegaPlasmaArc", 70.0f);
    d.field<&C::omega_plasma_front>("fDamageOmegaPlasmaFront", 70.0f);
    d.field<&C::omega_plasma_stream>("fDamageOmegaPlasmaStream", 70.0f);
    d.field<&C::omega_slap>("fDamageOmegaSlap", 90.0f);
    d.field<&C::omega_tail>("fDamageOmegaTail", 90.0f);
    d.field<&C::omega_stalactite>("fDamageOmegaStalactite", 10.0f);
    d.field<&C::omega_plasma_pool>("fDamageOmegaPlasmaPool", 10.0f);
    d.field<&C::omega_evolved_default>("fDamageOmegaEvolvedDefault", 60.0f);
    d.field<&C::omega_evolved_bite>("fDamageOmegaEvolvedBite", 60.0f);
    d.field<&C::omega_evolved_claw>("fDamageOmegaEvolvedClaw", 60.0f);
    d.field<&C::omega_evolved_plasma_arc>("fDamageOmegaEvolvedPlasmaArc", 70.0f);
    d.field<&C::omega_evolved_plasma_front>("fDamageOmegaEvolvedPlasmaFront", 70.0f);
    d.field<&C::omega_evolved_plasma_stream>("fDamageOmegaEvolvedPlasmaStream", 70.0f);
    d.field<&C::omega_evolved_slap>("fDamageOmegaEvolvedSlap", 90.0f);
    d.field<&C::omega_evolved_tail>("fDamageOmegaEvolvedTail", 90.0f);
    d.field<&C::omega_evolved_stalactite>("fDamageOmegaEvolvedStalactite", 10.0f);
    d.field<&C::omega_evolved_plasma_pool>("fDamageOmegaEvolvedPlasmaPool", 10.0f);
    d.field<&C::queen_default>("fDamageQueenDefault", 198.0f);
    d.field<&C::queen_plasma_arc>("fDamageQueenPlasmaArc", 198.0f);
    d.field<&C::queen_plasma_balls>("fDamageQueenPlasmaBalls", 198.0f);
    d.field<&C::queen_inside>("fDamageQueenInside", 5.0f);
    d.field<&C::queen_crushing>("fDamageQueenCrushing", 198.0f);
    d.field<&C::queen_short_assault>("fDamageQueenShortAssault", 198.0f);
    d.field<&C::queen_giant_bite>("fDamageQueenGiantBite", 198.0f);
    d.field<&C::ramulken_default>("fDamageRamulkenDefault", 10.0f);
    d.field<&C::ramulken_rush_attack>("fDamageRamulkenRushAttack", 50.0f);
    d.field<&C::ramulken_stronger_default>("fDamageRamulkenStrongerDefault", 10.0f);
    d.field<&C::ramulken_stronger_rush_attack>("fDamageRamulkenStrongerRushAttack", 50.0f);
    d.field<&C::ridley_default>("fDamageRidleyDefault", 100.0f);
    d.field<&C::ridley_tail_pricks>("fDamageRidleyTailPricks", 100.0f);
    d.field<&C::ridley_tail_pricks_advanced>("fDamageRidleyTailPricksAdvanced", 100.0f);
    d.field<&C::ridley_tail_pricks_advanced_shockwave>("fDamageRidleyTailPricksAdvancedShockwave", 100.0f);
    d.field<&C::ridley_circular_tail>("fDamageRidleyCircularTail", 100.0f);
    d.field<&C::ridley_tail_sweep>("fDamageRidleyTailSweep", 100.0f);
    d.field<&C::ridley_fire_ball>("fDamageRidleyFireBall", 100.0f);
    d.field<&C::ridley_fire_ball_big>("fDamageRidleyFireBallBig", 100.0f);
    d.field<&C::ridley_landing>("fDamageRidleyLanding", 100.0f);
    d.field<&C::ridley_grab>("fDamageRidleyGrab", 100.0f);
    d.field<&C::ridley_swipe>("fDamageRidleySwipe", 100.0f);
    d.field<&C::ridley_fire_sweep_ball>("fDamageRidleyFireSweepBall", 100.0f);
    d.field<&C::ridley_fire_sweep_shockwave>("fDamageRidleyFireSweepShockwave", 100.0f);
    d.field<&C::ridley_mega_swipe>("fDamageRidleyMegaSwipe", 100.0f);
    d.field<&C::ridley_stomp>("fDamageRidleyStomp", 100.0f);
    d.field<&C::ridley_drained>("fDamageRidleyDrained", 100.0f);
    d.field<&C::rock_icicle_default>("fDamageRockIcicleDefault", 15.0f);
    d.field<&C::tsumuri_alternative_default>("fDamageTsumuriAlternativeDefault", 20.0f);
    d.field<&C::tsumuri_default>("fDamageTsumuriDefault", 20.0f);
    d.field<&C::wall_fire_ball_default>("fDamageWallFireBallDefault", 60.0f);
    d.field<&C::wall_fire_ball>("fDamageWallFireBall", 100.0f);
    d.field<&C::wall_fire_ball_black_default>("fDamageWallFireBallBlackDefault", 60.0f);
    d.field<&C::wall_fire_ball_black>("fDamageWallFireBallBlack", 100.0f);
    d.field<&C::wall_fire_flame_default>("fDamageWallFireFlameDefault", 25.0f);
    d.field<&C::wall_fire_flame>("fDamageWallFireFlame", 40.0f);
    d.field<&C::wall_fire_flame_black_default>("fDamageWallFireFlameBlackDefault", 25.0f);
    d.field<&C::wall_fire_flame_black>("fDamageWallFireFlameBlack", 40.0f);
    d.field<&C::zeta_default>("fDamageZetaDefault", 60.0f);
    d.field<&C::zeta_bite>("fDamageZetaBite", 80.0f);
    d.field<&C::zeta_close_fire>("fDamageZetaCloseFire", 60.0f);
    d.field<&C::zeta_recovery>("fDamageZetaRecovery", 60.0f);
    d.field<&C::zeta_death_ceiling>("fDamageZetaDeathCeiling", 0.0f);
    d.field<&C::zeta_yank>("fDamageZetaYank", 30.0f);
    d.field<&C::zeta_fire_ball>("fDamageZetaFireBall", 70.0f);
    d.field<&C::zeta_bouncing_fire_ball>("fDamageZetaBouncingFireBall", 50.0f);
    d.field<&C::zeta_evolved_default>("fDamageZetaEvolvedDefault", 60.0f);
    d.field<&C::zeta_evolved_bite>("fDamageZetaEvolvedBite", 80.0f);
    d.field<&C::zeta_evolved_close_fire>("fDamageZetaEvolvedCloseFire", 60.0f);
    d.field<&C::zeta_evolved_recovery>("fDamageZetaEvolvedRecovery", 60.0f);
    d.field<&C::zeta_evolved_death_ceiling>("fDamageZetaEvolvedDeathCeiling", 0.0f);
    d.field<&C::zeta_evolved_yank>("fDamageZetaEvolvedYank", 30.0f);
    d.field<&C::zeta_evolved_fire_ball>("fDamageZetaEvolvedFireBall", 70.0f);
    d.field<&C::zeta_evolved_bouncing_fire_ball>("fDamageZetaEvolvedBouncingFireBall", 50.0f);
    d.field<&C::arachnus_statue>("fDamageArachnusStatue", 10.0f);
    d.field<&C::tsumuri_acid_drool>("fDamageTsumuriAcidDrool", 10.0f);
    d.field<&C::tsumuri_alternative_acid_drool>("fDamageTsumuriAlternativeAcidDrool", 10.0f);
}

constinit CClass CTunableFrozenComponent::s_class = a_tunable<CTunableFrozenComponent>("CTunableFrozenComponent");
CTunableFrozenComponent CTunableFrozenComponent::s_tunable;
// @ 0x002F1444
void CTunableFrozenComponent::declare(Declare<CTunableFrozenComponent>& d) {
    using C = CTunableFrozenComponent;
    d.field<&C::charged_color_r>("m_fChargedFrozenColorR", 0.52f);
    d.field<&C::charged_color_g>("m_fChargedFrozenColorG", 0.73f);
    d.field<&C::charged_color_b>("m_fChargedFrozenColorB", 0.83f);
    d.field<&C::charged_color_a>("m_fChargedFrozenColorA", 0.6f);
    d.field<&C::color_r>("m_fFrozenColorR", 0.0f);
    d.field<&C::color_g>("m_fFrozenColorG", 0.55f);
    d.field<&C::color_b>("m_fFrozenColorB", 0.85f);
    d.field<&C::color_a>("m_fFrozenColorA", 1.0f);
    d.field<&C::unfreeze_color_r>("m_fUnfreezeColorR", 0.0f);
    d.field<&C::unfreeze_color_g>("m_fUnfreezeColorG", 0.0f);
    d.field<&C::unfreeze_color_b>("m_fUnfreezeColorB", 0.5f);
    d.field<&C::default_color_r>("m_fDefaultColorR", 0.0f);
    d.field<&C::default_color_g>("m_fDefaultColorG", 0.0f);
    d.field<&C::default_color_b>("m_fDefaultColorB", 0.0f);
    d.field<&C::default_color_a>("m_fDefaultColorA", 1.0f);
    d.field<&C::normal_ice_model_min_scale>("m_fNormalIceModelMinScale", 0.5f);
    d.field<&C::chute_leech_charged>("m_fChuteleechChargedFrozenTime", 15.0f);
    d.field<&C::chute_leech>("m_fChuteleechNonChargedFrozenTime", 2.5f);
    d.field<&C::drivel_charged>("m_fDrivelChargedFrozenTime", 10.0f);
    d.field<&C::drivel>("m_fDrivelNonChargedFrozenTime", 1.5f);
    d.field<&C::drivel_stronger_charged>("m_fDrivelstrongerChargedFrozenTime", 10.0f);
    d.field<&C::drivel_stronger>("m_fDrivelstrongerNonChargedFrozenTime", 1.5f);
    d.field<&C::gawron_charged>("m_fGawronChargedFrozenTime", 10.0f);
    d.field<&C::gawron>("m_fGawronNonChargedFrozenTime", 1.5f);
    d.field<&C::glow_fly_charged>("m_fGlowflyChargedFrozenTime", 10.0f);
    d.field<&C::glow_fly>("m_fGlowflyNonChargedFrozenTime", 1.5f);
    d.field<&C::glow_fly_puzzle_charged>("m_fGlowflypuzzleChargedFrozenTime", 10.0f);
    d.field<&C::glow_fly_puzzle>("m_fGlowflypuzzleNonChargedFrozenTime", 1.5f);
    d.field<&C::gravitt_charged>("m_fGravittChargedFrozenTime", 5.0f);
    d.field<&C::gravitt>("m_fGravittNonChargedFrozenTime", 0.5f);
    d.field<&C::gravitt_adamant_charged>("m_fGravittadamantChargedFrozenTime", 5.0f);
    d.field<&C::gravitt_adamant>("m_fGravittadamantNonChargedFrozenTime", 1.0f);
    d.field<&C::gullugg_charged>("m_fGulluggChargedFrozenTime", 10.0f);
    d.field<&C::gullugg>("m_fGulluggNonChargedFrozenTime", 1.5f);
    d.field<&C::gullugg_stronger_charged>("m_fGulluggstrongerChargedFrozenTime", 10.0f);
    d.field<&C::gullugg_stronger>("m_fGulluggstrongerNonChargedFrozenTime", 1.5f);
    d.field<&C::gullugg_electric_charged>("m_fGulluggElectricChargedFrozenTime", 10.0f);
    d.field<&C::gullugg_electric>("m_fGulluggElectricNonChargedFrozenTime", 1.5f);
    d.field<&C::halzyn_charged>("m_fHalzynChargedFrozenTime", 5.0f);
    d.field<&C::halzyn>("m_fHalzynNonChargedFrozenTime", 0.5f);
    d.field<&C::hornoad_charged>("m_fHornoadChargedFrozenTime", 10.0f);
    d.field<&C::hornoad>("m_fHornoadNonChargedFrozenTime", 1.5f);
    d.field<&C::hornoad_stronger_charged>("m_fHornoadstrongerChargedFrozenTime", 10.0f);
    d.field<&C::hornoad_stronger>("m_fHornoadstrongerNonChargedFrozenTime", 1.5f);
    d.field<&C::metroid_charged>("m_fMetroidChargedFrozenTime", 3.0f);
    d.field<&C::metroid>("m_fMetroidNonChargedFrozenTime", 0.5f);
    d.field<&C::moheek_charged>("m_fMoheekChargedFrozenTime", 10.0f);
    d.field<&C::moheek>("m_fMoheekNonChargedFrozenTime", 1.5f);
    d.field<&C::moheek_wall_charged>("m_fMoheekwallChargedFrozenTime", 10.0f);
    d.field<&C::moheek_wall>("m_fMoheekwallNonChargedFrozenTime", 1.5f);
    d.field<&C::moto_charged>("m_fMotoChargedFrozenTime", 5.0f);
    d.field<&C::moto>("m_fMotoNonChargedFrozenTime", 0.5f);
    d.field<&C::moto_stronger_charged>("m_fMotoStrongerChargedFrozenTime", 5.0f);
    d.field<&C::moto_stronger>("m_fMotoStrongerNonChargedFrozenTime", 0.5f);
    d.field<&C::ramulken_charged>("m_fRamulkenChargedFrozenTime", 5.0f);
    d.field<&C::ramulken>("m_fRamulkenNonChargedFrozenTime", 0.5f);
    d.field<&C::ramulken_stronger_charged>("m_fRamulkenstrongerChargedFrozenTime", 5.0f);
    d.field<&C::ramulken_stronger>("m_fRamulkenstrongerNonChargedFrozenTime", 0.5f);
    d.field<&C::rock_icicle_charged>("m_fRockicicleChargedFrozenTime", 10.0f);
    d.field<&C::rock_icicle>("m_fRockicicleNonChargedFrozenTime", 1.5f);
    d.field<&C::tsumuri_charged>("m_fTsumuriChargedFrozenTime", 5.0f);
    d.field<&C::tsumuri>("m_fTsumuriNonChargedFrozenTime", 0.5f);
    d.field<&C::tsumuri_alternative_charged>("m_fTsumurialternativeChargedFrozenTime", 5.0f);
    d.field<&C::tsumuri_alternative>("m_fTsumurialternativeNonChargedFrozenTime", 0.5f);
    d.field<&C::power_beam_damage_factor>("m_fPowerBeamDamageMult", 1.0f);
    d.field<&C::wave_beam_damage_factor>("m_fWaveBeamDamageMult", 1.0f);
    d.field<&C::spazer_beam_damage_factor>("m_fSpazerBeamDamageMult", 1.0f);
    d.field<&C::plasma_beam_damage_factor>("m_fPlasmaBeamDamageMult", 1.0f);
    d.field<&C::ice_beam_damage_factor>("m_fIceBeamDamageMult", 1.0f);
    d.field<&C::grapple_beam_damage_factor>("m_fGrappleBeamDamageMult", 1.0f);
    d.field<&C::missile_damage_factor>("m_fMissileDamageMult", 1.0f);
    d.field<&C::super_missile_damage_factor>("m_fSuperMissileDamageMult", 1.0f);
    d.field<&C::wave_beam_boost_damage_factor>("m_fWaveBeamWeaponBoostDamageMult", 1.0f);
    d.field<&C::spazer_beam_boost_damage_factor>("m_fSpazerBeamWeaponBoostDamageMult", 1.0f);
    d.field<&C::plasma_beam_boost_damage_factor>("m_fPlasmaBeamWeaponBoostDamageMult", 1.0f);
    d.field<&C::bomb_damage_factor>("m_fBombDamageMult", 1.0f);
    d.field<&C::spider_impulse_damage_factor>("m_fSpiderImpulseDamageMult", 1.0f);
}

constinit CClass CTunableEnemyLifeComponent::s_class = a_tunable<CTunableEnemyLifeComponent>("CTunableEnemyLifeComponent");
CTunableEnemyLifeComponent CTunableEnemyLifeComponent::s_tunable;
// @ 0x00363C54
void CTunableEnemyLifeComponent::declare(Declare<CTunableEnemyLifeComponent>& d) {
    using C = CTunableEnemyLifeComponent;
    d.field<&C::death_phase_displacement_factor_override>("m_fDeathPhaseDisplacementFactorOverride", 0.4f);
}

constinit CClass CTunableSwarmDamage::s_class = a_tunable<CTunableSwarmDamage>("CTunableSwarmDamage");
CTunableSwarmDamage CTunableSwarmDamage::s_tunable;
// @ 0x003E24E0
void CTunableSwarmDamage::declare(Declare<CTunableSwarmDamage>& d) {
    using C = CTunableSwarmDamage;
    d.field<&C::charged_impact_extra_radius>("fChargedImpactExtraRadius", 10.0f);
    d.field<&C::lightning_armor_impact_radius>("fLightningArmorImpactRadius", 15.0f);
    d.field<&C::missile_collider_radius>("fMissileColliderRadius", 20.0f);
    d.field<&C::missile_splash_damage_radius>("fMissileSplashDamageRadius", 30.0f);
    d.field<&C::super_missile_splash_damage_radius>("fSuperMissileSplashDamageRadius", 60.0f);
}

constinit CClass CFleechSwarmSound::s_class = a_tunable<CFleechSwarmSound>("CFleechSwarmSound");
CFleechSwarmSound CFleechSwarmSound::s_tunable;
// @ 0x003B6D3C
void CFleechSwarmSound::declare(Declare<CFleechSwarmSound>& d) {
    using C = CFleechSwarmSound;
    d.field<&C::pursuit>("sSoundPursuit", "actors/fleechswarm/fleechswarm_pursuit.wav");
    d.field<&C::relax>("sSoundRelax", "actors/fleechswarm/fleechswarm_relax.wav");
}

constinit CClass CFleechSwarmEffectsSound::s_class = a_tunable<CFleechSwarmEffectsSound>("CFleechSwarmEffectsSound");
CFleechSwarmEffectsSound CFleechSwarmEffectsSound::s_tunable;
// @ 0x0041515C
void CFleechSwarmEffectsSound::declare(Declare<CFleechSwarmEffectsSound>& d) {
    using C = CFleechSwarmEffectsSound;
    d.field<&C::death_1>("sSoundDeath1", "actors/fleechswarm/fleechswarm_death_01.wav");
    d.field<&C::death_2>("sSoundDeath2", "actors/fleechswarm/fleechswarm_death_02.wav");
    d.field<&C::relax>("sSoundRelax", "actors/fleechswarm/fleechswarm_relax.wav");
    d.field<&C::tear>("sSoundTear", "actors/fleechswarm/fleechswarm_tear.wav");
    d.field<&C::pursuit>("sSoundPursuit", "actors/fleechswarm/fleechswarm_pursuit.wav");
}

constinit CClass CTunableTeamManager::s_class = a_tunable<CTunableTeamManager>("CTunableTeamManager");
CTunableTeamManager CTunableTeamManager::s_tunable;
// @ 0x002745D4
void CTunableTeamManager::declare(Declare<CTunableTeamManager>& d) {
    using C = CTunableTeamManager;
    d.field<&C::coordinated_attacks_min_time>("fCoordinatedAttacksMinTime", 0.0f);
    d.field<&C::coordinated_attacks_max_time>("fCoordinatedAttacksMaxTime", 0.0f);
}

constinit CClass CTunableHusks::s_class = a_tunable<CTunableHusks>("CTunableHusks");
CTunableHusks CTunableHusks::s_tunable;
// @ 0x003358CC
void CTunableHusks::declare(Declare<CTunableHusks>&) {}

}  // namespace msr::game
