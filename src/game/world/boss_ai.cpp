#include "game/world/boss_ai.h"

#include <string>

#include "crt/arm_float.h"
#include "game/reflection/declare.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBossAIComponent::s_class = an_abstract_class<CCharClassBossAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassBossAIComponent");
constinit CClass CBossAIComponent::s_class = a_class<CBossAIComponent, CBehaviorTreeAIComponent>("CBossAIComponent");
constinit CClass CBossLifeComponent::s_class = a_class<CBossLifeComponent, CEnemyLifeComponent>("CBossLifeComponent");

void CCharClassBossAIComponent::declare(Declare<CCharClassBossAIComponent>& d) {
    using C = CCharClassBossAIComponent;
    d.property<&C::m_camera_in_view>("m_bUseIsInFrustumForBossCamera", true);
    d.property<&C::m_missiles>("m_fMissilesInDeath", 15.0f);
    d.property<&C::m_super_missiles>("m_fSuperMissilesInDeath", 0.0f);
    d.property<&C::m_power_bombs>("m_fPowerBombsInDeath", 0.0f);
    d.property<&C::m_special_energy>("m_fSpecialEnergyInDeath", 50.0f);
    d.property<&C::m_energy>("m_fLifeInDeath", 0.0f);
    d.property<&C::m_camera_from>("m_iDeathCameraInitFrame", 0);
    d.property<&C::m_camera_comes_for>("m_fDeathCameraInterpolationEnterTime", 1.0f);
    d.property<&C::m_camera_goes_for>("m_fDeathCameraInterpolationExitTime", 1.0f);
    d.property<&C::m_gets_angry>("m_bUseAngry", false);
    d.field<&C::m_leaves_turns_itself>("m_bManuallyRemoveFromTeamManager", false);
    d.property<&C::m_shows_life>("m_bWantsLifeFeedback", false);
    d.property<&C::m_recovers>("m_fRecoverLifeSpeed", -1.0f);
    d.property<&C::m_death_stops_input>("m_bRemovePlayerInputOnDeath", true);
    d.property<&C::m_death_guards_player>("m_bSetPlayerInvulnerableWithReactionOnDeath", true);
    d.field<&C::m_missile_sound_chance>("m_fMissileDamageSoundProbability", 0.0f);
    d.field<&C::m_missile_sound_pause>("m_fMissileDamageSoundMinTimeBetween", 1.0f);
    d.field<&C::m_missile_sound_1>("m_sMissileDamageSound01", "");
    d.field<&C::m_missile_sound_2>("m_sMissileDamageSound02", "");
}

void CCharClassBossAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_dies_of_spider_boost = false;
}

void CCharClassBossAIComponent::after_reading() {
    CCharClassBehaviorTreeAIComponent::after_reading();
    m_sleeps_out_of_view = false;
}

void CBossAIComponent::declare(Declare<CBossAIComponent>& d) {
    using C = CBossAIComponent;
    d.field<&C::m_left_landmark>("m_sArenaLeftLandmark", "");
    d.field<&C::m_right_landmark>("m_sArenaRightLandmark", "");
    d.field<&C::m_arena_margin>("m_fArenaLimitDist", 0.0f);
    d.function<&C::add_camera>("AddBossCamera");
    d.told<&C::set_camera>("SetBossCamera", "");
    d.function<&C::add_floor>("AddBossCameraFloorLandmark");
    d.function<&C::add_ceiling>("AddBossCameraCeilingLandmark");
    d.function<&C::add_door>("AddBossDoor");
    d.function<&C::add_door_until_death>("AddBossDoorUnlockedOnDeath");
}

namespace {
void not_there(const char* what) { log_once(std::string("A boss's fight isn't ported, so a script asks for this in vain: ") + what); }
}  // namespace

void CBossAIComponent::add_camera(const char*) { not_there("AddBossCamera"); }
void CBossAIComponent::set_camera(MemoryStream&) { not_there("SetBossCamera"); }
void CBossAIComponent::add_floor(const char*) { not_there("AddBossCameraFloorLandmark"); }
void CBossAIComponent::add_ceiling(const char*) { not_there("AddBossCameraCeilingLandmark"); }
void CBossAIComponent::add_door(const char*) { not_there("AddBossDoor"); }
void CBossAIComponent::add_door_until_death(const char*) { not_there("AddBossDoorUnlockedOnDeath"); }

void CBossAIComponent::renew() {
    CBehaviorTreeAIComponent::renew();
    m_is_inside = m_fights = false;
    m_inside_for = m_outside_for = m_fights_for = m_since_attack = 0;
}

void CBossAIComponent::attack_ended() {
    CBehaviorTreeAIComponent::attack_ended();
    m_since_attack = 0;
}

HitResult CBossAIComponent::met_hit(Hit& hit) {
    if (!m_fights) hit.m_damage = 0;
    return CBehaviorTreeAIComponent::met_hit(hit);
}

void CBossAIComponent::step(float delta) {
    m_since_attack = canonical(m_since_attack + delta);
    m_fights_for = m_fights ? canonical(m_fights_for + delta) : 0.0f;
    m_is_inside = is_inside_spawn_shape(*entity, false);
    float &now = m_is_inside ? m_inside_for : m_outside_for, &other = m_is_inside ? m_outside_for : m_inside_for;
    now = canonical(now + delta);
    other = 0;
    CBehaviorTreeAIComponent::step(delta);
}

}  // namespace msr::game
