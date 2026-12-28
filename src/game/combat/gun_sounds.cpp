// What a shot sounds like where it ends: of a gun, by what it hit. docs/audio.md, "Shots that hit".
#include "game/combat/guns.h"

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/ai_component.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/door_life.h"
#include "game/world/door_shield_life.h"

namespace msr::game {

namespace {

const StringId kDefault("DEFAULT"), kFlesh("FLESH_IMPACT"), kWall("WALL_IMPACT"), kShield("SHIELD_IMPACT");   // @ 0x00708170, 0x007082EC, 0x00708F8C, 0x00708D10

struct Heard {
    float volume, pitch;
    float far = 1400;
};

void sound(const StringId& file, const Heard& how, const StringId& limited_as, const Vector3& at) {
    begin_sound_at({.file = file, .limited_as = limited_as, .volume = how.volume, .pitch = how.pitch}, at, 600, how.far);
}

// One of three, of which the last is a little higher.
void one_of(const StringId (&files)[3], float volume, const StringId& limited_as, const Vector3& at) {
    const StringId& file = any_of({&files[0], &files[1], &files[2]});
    sound(file, {volume, &file == &files[2] ? 1.05f : 1.0f}, limited_as, at);
}

// Three shots at once sound alike on everything. @ 0x00254360
bool is_one_of_three(uint32_t kinds, const Vector3& at) {
    if (!(kinds & Shot::kThreeAtOnce)) return false;
    static const StringId kFiles[] = {StringId("weapons/wboost_impact_01.wav"), StringId("weapons/wboost_impact_02.wav"), StringId("weapons/wboost_impact_03.wav"),
                                      StringId("weapons/wboost_impact_04.wav"), StringId("weapons/wboost_impact_05.wav")};
    static constexpr float kPitches[] = {1, 1, 1.05f, 0.95f, 0.95f};
    const StringId& file = any_of({&kFiles[0], &kFiles[1], &kFiles[2], &kFiles[3], &kFiles[4]});
    sound(file, {0.6f, kPitches[&file - kFiles]}, kDefault, at);
    return true;
}

void beam_on_wall(uint32_t kinds, const Vector3& at, bool through, const StringId& limited_as) {
    static const StringId kFiles[] = {StringId("weapons/singleshot_wallimpact_01.wav"), StringId("weapons/singleshot_wallimpact_02.wav"), StringId("weapons/singleshot_wallimpact_03.wav")};
    // A beam that flies through walls isn't heard at them, unless it uncovers what is in them.
    if (is_one_of_three(kinds, at) || (through && g_block_rules.m_uncovers == Uncovers::kAnyWeaponButBeams)) return;
    one_of(kFiles, 0.5f, limited_as, at);
}

// As the creature's settings have it.
void beam_on_creature(uint32_t kinds, const Vector3& at, const CEntity* whom) {
    if (is_one_of_three(kinds, at)) return;
    const CComponent* const ai = whom ? whom->way(Way::kAI) : nullptr;
    if (ai && ai->settings) sound(static_cast<const CCharClassAIComponent*>(ai->settings)->hit_sound(kinds), {0.5f, 1.05f}, kFlesh, at);   // FIX (A): the original reads through null without settings
}

void ice(const Vector3& at) {
    static const StringId kFiles[] = {StringId("weapons/ice_hit_01.wav"), StringId("weapons/ice_hit_02.wav"), StringId("weapons/ice_hit_03.wav")};   // @ 0x00749FF4
    one_of(kFiles, 0.6f, kDefault, at);
}

void missile_hits(const Vector3& at) {
    static const StringId kFiles[] = {StringId("weapons/rocket_hit_01.wav"), StringId("weapons/rocket_hit_02.wav"), StringId("weapons/rocket_hit_03.wav")};
    one_of(kFiles, 0.4f, kDefault, at);
}

void missile_kept_off(const Vector3& at) {
    static const StringId kOne("weapons/rocket_block_01.wav"), kOther("weapons/rocket_block_02.wav");
    sound(any_of({&kOne, &kOther}), {0.6f, 1, 3500}, kDefault, at);
}

}  // namespace

void CGun::note_hurt() { m_hurt_at = g_game->m_game_time; }

void CGun::sound_of_shield(uint32_t kinds, const Vector3& at, const CEntity* whom) const {
    static const StringId kLife("LIFE");
    if (!whom) return;
    const CComponent* const ai = whom->way(Way::kAI);
    const CComponent* const life = ai ? nullptr : whom->part(kLife);
    if (ai ? !ai->settings : !life || !(is_a(*life, &CDoorLifeComponent::s_class) || is_a(*life, &CDoorShieldLifeComponent::s_class))) return;
    const CTunableGun& numbers = CTunableGun::s_tunable;
    const bool just_hurt = crt::canonical(g_game->m_game_time - m_hurt_at) <= numbers.hit_missed_modifier_duration;
    const float volume = crt::canonical((just_hurt ? numbers.hit_missed_modifier_volume : 1.0f) * 0.5f);
    if (ai) sound(static_cast<const CCharClassAIComponent*>(ai->settings)->shield_sound(kinds), {volume, 1.05f, 500000}, kShield, at);
    else sound(any_shield_sound(), {volume, 1.05f}, kShield, at);
}

void CPowerBeamGun::sound_of_wall(uint32_t kinds, const Vector3& at) { beam_on_wall(kinds, at, false, kDefault); }
void CPowerBeamGun::sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) { note_hurt(), beam_on_creature(kinds, at, whom); }
void CPowerBeamGun::sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }
void CPowerBeamGun::sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }

void CIceBeamGun::sound_of_wall(uint32_t kinds, const Vector3& at) {
    if (!is_one_of_three(kinds, at)) ice(at);
}
void CIceBeamGun::sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity*) { note_hurt(), CIceBeamGun::sound_of_wall(kinds, at); }
void CIceBeamGun::sound_of_no_harm(uint32_t, const Vector3& at, const CEntity*) { ice(at); }
void CIceBeamGun::sound_of_nothing(uint32_t, const Vector3& at, const CEntity*) { ice(at); }

void CWaveBeamGun::sound_of_wall(uint32_t kinds, const Vector3& at) { beam_on_wall(kinds, at, true, kDefault); }
void CWaveBeamGun::sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity*) {
    static const StringId kFiles[] = {StringId("weapons/singleshot_fleshimpact_01.wav"), StringId("weapons/singleshot_fleshimpact_02.wav"), StringId("weapons/singleshot_fleshimpact_03.wav")};
    note_hurt();
    if (!is_one_of_three(kinds, at)) one_of(kFiles, 0.5f, kDefault, at);   // on metal too
}
void CWaveBeamGun::sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }
void CWaveBeamGun::sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }

void CPlasmaBeamGun::sound_of_wall(uint32_t kinds, const Vector3& at) { beam_on_wall(kinds, at, true, kWall); }
void CPlasmaBeamGun::sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) { note_hurt(), beam_on_creature(kinds, at, whom); }
void CPlasmaBeamGun::sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }
void CPlasmaBeamGun::sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }

void CSpazerBeamGun::sound_of_wall(uint32_t kinds, const Vector3& at) { beam_on_wall(kinds, at, true, kWall); }
void CSpazerBeamGun::sound_of_hurt(uint32_t kinds, const Vector3& at, const CEntity* whom) { note_hurt(), beam_on_creature(kinds, at, whom); }
void CSpazerBeamGun::sound_of_no_harm(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }
void CSpazerBeamGun::sound_of_nothing(uint32_t kinds, const Vector3& at, const CEntity* whom) { sound_of_shield(kinds, at, whom); }

// Of both kinds of missiles. A hurt creature doesn't quiet the next one that is missed: the original doesn't note the time here.
void CMissileBaseGun::sound_of_wall(uint32_t, const Vector3& at) { missile_hits(at); }
void CMissileBaseGun::sound_of_hurt(uint32_t, const Vector3& at, const CEntity*) { missile_hits(at); }
void CMissileBaseGun::sound_of_no_harm(uint32_t, const Vector3& at, const CEntity*) { missile_kept_off(at); }
void CMissileBaseGun::sound_of_nothing(uint32_t, const Vector3& at, const CEntity*) { missile_kept_off(at); }

}  // namespace msr::game
