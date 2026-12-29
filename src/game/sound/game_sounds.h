// The game's one player of sounds, for all that asks for an effect (game_music.h: for music), and its mixing in the game's step. docs/audio.md
#pragma once
#include <memory>

#include "game/sound/music_keeper.h"
#include "game/sound/sound_player.h"
#include "platform/audio/mixer.h"
#include "platform/audio/step_sound.h"

namespace msr::file { class Registry; }

namespace msr::game {

extern sound::SoundPlayer* g_sounds;   // at 0x0076F340. Null in tests of single parts: there whatever is asked for counts as heard until it is stopped

sound::SoundId begin_sound(const sound::Effect& what);                                              // 0x0016C948, by the game's clock
sound::SoundId begin_sound_at(const sound::Effect& what, const Vector3& at, float near, float far);   // 0x001B1CA8
extern void (*on_sound_asked)(const sound::Effect& what, const Vector3* at, float near, float far);   // ours alone, for the tests: before the two above. Without a place both numbers are 0
bool sound_is_heard(sound::SoundId sound);
const sound::SoundPlayer::Sound* look_at_sound(sound::SoundId sound);   // null when it isn't heard
uint32_t sounds_heard_of(const StringId& file);                     // 0x005CC75C
void stop_sound(sound::SoundId sound);                              // 0x001B237C
void fade_sound_out(sound::SoundId sound, float seconds, float after = -1);   // 0x001E490C
void set_sound_pitch(sound::SoundId sound, float pitch);            // 0x0019BC68
void set_pitch_of_sounds(float pitch);                               // of every effect but those that keep theirs. 0x0051D2DC
void keep_sound_pitch(sound::SoundId sound);                        // 0x0059774C
void set_sound_loudness(sound::SoundId sound, float volume);        // 0x0019BB6C
void place_sound(sound::SoundId sound, const Vector3& at);          // 0x0019BC04
void silence_effects();                                             // 0x001510D8, until let_sound_groups_go_on()
void end_muffling();                                                // the low-pass over them. 0x0051D560 with -1
Vector3 sound_ear();                                                // where the player of sounds has the ear
void place_sound_ear(const Vector3& at, const Vector3& looks_at);   // upright. 0x001B2090
void load_sound(const StringId& file);                                                              // 0x001B1A7C, from the game's resources
void unload_sound(const StringId& file);                                                            // 0x0051C578

// All of it, as long as the game runs. The resources outlive it.
class GameSound {
 public:
    GameSound(const file::Registry& files, resource::ResourceManager& resources, audio::SoundDevice* device, int ahead_milliseconds);
    ~GameSound();
    GameSound(const GameSound&) = delete;
    GameSound& operator=(const GameSound&) = delete;

    void step() { m_steps.step(); }   // after the game's own step
    void hold() { m_steps.hold(); }   // instead of it, while the game stands still
    void step_alone(float delta) { m_player.step(delta), m_steps.step(); }   // or this, when it is to be heard meanwhile

 private:
    audio::Mixer m_mixer;
    sound::SoundPlayer m_player;
    sound::MusicKeeper m_music;
    audio::StepSound m_steps;
};

}  // namespace msr::game
