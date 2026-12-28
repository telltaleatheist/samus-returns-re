// The game's one player of effects, for all that asks for a sound, and its mixing in the game's step. docs/audio.md
#pragma once
#include <memory>

#include "game/sound/sound_player.h"
#include "platform/audio/mixer.h"
#include "platform/audio/step_sound.h"

namespace msr::file { class Registry; }

namespace msr::game {

extern sound::SoundPlayer* g_sounds;   // at 0x0076F340. Null in tests of single parts: there whatever is asked for counts as heard until it is stopped

sound::SoundId begin_sound(const sound::Effect& what);                                              // 0x0016C948, by the game's clock
sound::SoundId begin_sound_at(const sound::Effect& what, const Vector3& at, float near, float far);   // 0x001B1CA8
bool sound_is_heard(sound::SoundId sound);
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

 private:
    audio::Mixer m_mixer;
    sound::SoundPlayer m_player;
    audio::StepSound m_steps;
};

}  // namespace msr::game
