#include "game/sound/game_sounds.h"

#include <string>

#include "game/engine/game_clock.h"
#include "game/file/devices.h"
#include "game/sound/game_music.h"
#include "game/world/component.h"
#include "platform/clock/step_pacer.h"

namespace msr::game {

using sound::Effect;
using sound::SoundId;

sound::SoundPlayer* g_sounds = nullptr;
static resource::ResourceManager* sound_files = nullptr;

static float now() { return g_clock ? g_clock->m_total : 0; }

void (*on_sound_asked)(const Effect& what, const Vector3* at, float near, float far) = nullptr;

SoundId begin_sound(const Effect& what) {
    if (on_sound_asked) on_sound_asked(what, nullptr, 0, 0);
    return g_sounds ? g_sounds->begin(what, now()) : 1;
}
SoundId begin_sound_at(const Effect& what, const Vector3& at, float near, float far) {
    if (on_sound_asked) on_sound_asked(what, &at, near, far);
    return g_sounds ? g_sounds->begin_at(what, at, near, far, now()) : 1;
}

bool sound_is_heard(SoundId sound) { return g_sounds ? g_sounds->is_heard(sound) : sound != 0; }

const sound::SoundPlayer::Sound* look_at_sound(SoundId sound) { return g_sounds ? g_sounds->look_at(sound) : nullptr; }
uint32_t sounds_heard_of(const StringId& file) { return g_sounds ? g_sounds->heard_of(file) : 0; }
void stop_sound(SoundId sound) {
    if (g_sounds) g_sounds->stop(sound);
}
void fade_sound_out(SoundId sound, float seconds, float after) {
    if (g_sounds) g_sounds->fade_out(sound, seconds, after);
}
void set_sound_pitch(SoundId sound, float pitch) {
    if (g_sounds) g_sounds->set_pitch(sound, pitch);
}
void set_pitch_of_sounds(float pitch) {
    if (g_sounds) g_sounds->set_pitch_of_all(pitch);
}
void keep_sound_pitch(SoundId sound) {
    if (g_sounds) g_sounds->keep_pitch(sound);
}
void set_sound_loudness(SoundId sound, float volume) {
    if (g_sounds) g_sounds->set_volume(sound, volume);
}
void place_sound(SoundId sound, const Vector3& at) {
    if (g_sounds) g_sounds->set_place(sound, at);
}
void silence_effects() {
    if (g_sounds) g_sounds->silence_groups(1u << sound::kEffects, true);
}
void end_muffling() {
    if (g_sounds) g_sounds->muffle(-1, 0);
}
Vector3 sound_ear() { return g_sounds ? g_sounds->ear() : Vector3{0, 0, 0}; }
void place_sound_ear(const Vector3& at, const Vector3& looks_at) {
    if (g_sounds) g_sounds->place_ear(at, looks_at, {0, 1, 0});
}

void load_sound(const StringId& file) {
    if (g_sounds && !g_sounds->load(*sound_files, file)) log_once(std::string("A sound's file isn't there: ") + file.c_str());
}

void unload_sound(const StringId& file) {
    if (g_sounds) g_sounds->unload(file);
}

GameSound::GameSound(const file::Registry& files, resource::ResourceManager& resources, audio::SoundDevice* device, int ahead_milliseconds)
    : m_player(m_mixer), m_music(m_player), m_steps(m_mixer, device, ahead_milliseconds, int(kStepsPerSecond)) {
    file::FilePtr limits;
    if (files.open_file("system/snd/soundlimits.blsnd", &limits)) m_player.start(limits->bytes());
    m_player.on_not_loaded = [](const StringId& file) { log_once(std::string("A sound was asked for that isn't loaded: ") + file.c_str()); };
    m_player.streams().take_files(&files);
    file::FilePtr pieces;
    if (files.open_file("system/snd/scenariomusicdefs.bmdefs", &pieces)) m_music.read(pieces->bytes());
    m_steps.before_frame = [this] { m_player.frame(float(audio::kFramePairs / audio::kDspRate)); };
    sound_files = &resources;
    g_sounds = &m_player;
    g_music = &m_music;
}

GameSound::~GameSound() {
    g_music = nullptr;
    g_sounds = nullptr;
    sound_files = nullptr;
}

}  // namespace msr::game
