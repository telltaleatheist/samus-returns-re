#include "game/world/sound_there.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/devices.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/level_music.h"

namespace msr::game {
namespace {

void note(AreaSoundAsked what) {
    constexpr size_t kMost = 8;
    g_area_sounds.push_back(std::move(what));
    if (g_area_sounds.size() > kMost) g_area_sounds.pop_front();
}

// How long a sound's file (CWAV) is: what it has of samples by how many of them are played in a second. 0 for one that can't be read.
float seconds_of(file::Bytes sound) {
    const auto word = [sound](size_t at) {
        uint32_t value = 0;
        if (at <= sound.size() && sound.size() - at >= sizeof value) std::memcpy(&value, sound.data() + at, sizeof value);
        return value;
    };
    const size_t info = word(0x18);
    if (word(0) != 0x56415743 || word(info) != 0x4F464E49 || !word(info + 0x0C)) return 0;   // "CWAV", "INFO"
    if (word(info + 0x08) >> 8 & 0xFF) return std::numeric_limits<float>::infinity();        // it repeats
    return float(double(word(info + 0x14)) / word(info + 0x0C));
}

}  // namespace

SoundThere g_sound_there;
AreaMusic g_area_music;
MusicStream g_music_stream;
const file::Registry* g_sound_files = nullptr;
std::vector<AreaSound> g_area_loops;
std::deque<AreaSoundAsked> g_area_sounds;
Vector3 g_ear{0, 0, 0};

void let_it_sound(const SoundThere& so) {
    g_sound_there = so;
    if (g_sounds) g_sounds->muffle(so.m_low_pass_filter, 0.2f);
}

void begin_area_music(const String& preset, MusicChange change) {
    if (!*preset.c_str()) return;
    g_area_music = {preset, change};
    play_music(preset.c_str(), sound::kTrigger, sound::kResumes, -1, -1, uint32_t(change));
}

void end_area_music() {
    g_area_music = {};
    stop_music(1u << sound::kTrigger, sound::kThenNext | sound::kNorWaiting);
}

// The scripts' names end in .wav, the files' in .bcwav (0x001EC650).
void play_music_stream(const char* path) {
    sound::Piece piece;
    piece.fade_in = 1.0f / 30;
    piece.change = 2;
    piece.follows_volume = false;
    play_music_stream(path, 0, piece, sound::kResumes | sound::kNeverHeld);
}

void play_music_stream(const char* path, size_t place, sound::Piece piece, uint32_t way) {
    piece.file = StringId(path);
    piece.importance = sound::kScript;
    play_music_file(place, std::move(piece), way);
    const std::string name(path);
    file::FilePtr sound;
    if (!g_clock || !g_sound_files || !name.ends_with(".wav") || !g_sound_files->open_file("rom:sounds/" + name.substr(0, name.size() - 4) + ".bcwav", &sound)) return;
    g_music_stream = {String(path), g_clock->m_total + seconds_of(sound->bytes())};
}

void end_music_stream() {
    g_music_stream = {};
    if (!begin_level_music_again()) stop_music(sound::kAllMusic & ~(1u << sound::kLoading), sound::kNorWaiting, 0);
}

bool music_stream_is_there(const char* path) {
    if (g_sounds) return g_sounds->streams().is_there(StringId(path));
    return g_clock && *path && g_music_stream.m_path == path && g_clock->m_total < g_music_stream.m_ends_at;
}

bool waits_for_arrival_music(float has_waited) { return music_stream_is_there("streams/music/matad_jintojo_32728k.wav") && has_waited < 10; }

uint32_t begin_area_sound(AreaSound sound) {
    static uint32_t last = 0;
    if (g_sounds) {
        std::erase_if(g_area_loops, [](const AreaSound& each) { return !area_sound_is_there(each.m_handle); });
        sound::Effect what;
        what.file = sound.m_name, what.volume = sound.m_volume, what.pitch = sound.m_pitch, what.fade_in = sound.m_fade_in, what.repeats = sound.m_repeats;
        sound.m_handle = sound.m_everywhere ? begin_sound(what) : begin_sound_at(what, sound.m_at, sound.m_near, sound.m_far);
        if (!sound.m_handle) return 0;
    } else {
        if (++last == 0) ++last;
        sound.m_handle = last;
    }
    const uint32_t handle = sound.m_handle;
    note({sound, false, 0});
    if (sound.m_repeats) g_area_loops.push_back(std::move(sound));
    return handle;
}

bool area_sound_is_there(uint32_t handle) {
    return handle && (g_sounds ? look_at_sound(handle) != nullptr : std::ranges::find(g_area_loops, handle, &AreaSound::m_handle) != g_area_loops.end());
}

void move_area_sound(uint32_t handle, const Vector3& to) {
    const auto found = std::ranges::find(g_area_loops, handle, &AreaSound::m_handle);
    if (found != g_area_loops.end()) found->m_at = to;
    place_sound(handle, to);
}

void end_area_sound(uint32_t handle, float fade_out) {
    if (!handle) return;
    if (fade_out > 0) fade_sound_out(handle, fade_out);
    else stop_sound(handle);
    const auto found = std::ranges::find(g_area_loops, handle, &AreaSound::m_handle);
    if (found != g_area_loops.end()) {
        note({*found, true, fade_out});
        g_area_loops.erase(found);
        return;
    }
    const auto its = [handle](const AreaSoundAsked& each) { return !each.m_sound.m_repeats && each.m_sound.m_handle == handle; };
    const auto once = std::ranges::find_if(g_area_sounds, its);
    const bool ended = std::ranges::any_of(g_area_sounds, [&its](const AreaSoundAsked& each) { return its(each) && each.m_ends; });
    if (once != g_area_sounds.end() && !ended) note({once->m_sound, true, fade_out});
}

void place_ear(const Vector3& camera, const Vector3& player, float share) {
    using crt::canonical;
    const float x = canonical(player.x - camera.x), y = canonical(player.y - camera.y), z = canonical(player.z - camera.z);
    const float distance = canonical(std::sqrt(x * x + y * y + z * z)), way = canonical(share * distance);
    const float one = canonical(1.0f / canonical(distance + 0x1.a36e2ep-14f));      // 0.0001 more, so that it is a number
    g_ear = {canonical(camera.x + x * one * way), canonical(camera.y + y * one * way), canonical(camera.z + z * one * way)};
}

}  // namespace msr::game
