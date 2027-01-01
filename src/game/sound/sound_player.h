// The game's sound effects: who asks for one, what is refused, and which voice of the mixer each has. docs/audio.md, "The way of an effect".
// The object at 0x0076F340 (0x001275C8), and in it from +0x04 on the one that has the voices (0x00156CA8). Its streams are in stream_player.h.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/sound/sound_group.h"
#include "game/sound/sound_id.h"
#include "game/sound/stream_player.h"
#include "game/sound/voice_settings.h"
#include "game/sound/wave_file.h"
#include "platform/audio/mixer.h"

namespace msr::resource {
class Resource;
class ResourceManager;
}  // namespace msr::resource

namespace msr::sound {

// How many may be heard at once of each name, from system/snd/soundlimits.blsnd.
class SoundLimits {
 public:
    void read(data::Bytes file);                // 0x0051D8DC
    bool allows(uint32_t name) const;           // 0x001BD3EC
    void count(uint32_t name);                  // 0x001B24C8
    void uncount(uint32_t name);                // 0x001B246C

    struct Limit {
        uint32_t name = 0xFFFFFFFF, most = 0, now = 0;
    };
    uint32_t m_most = 0;                        // +0x00: of a name that isn't listed. 0: none at all
    std::vector<Limit> m_limits;                // +0x04. One that isn't listed joins as it is first heard
};

// What is asked for.
struct Effect {
    StringId file;                              // as the game names it: "weapons/shot.wav"
    StringId limited_as{"DEFAULT"};             // the name that its limit goes by (0x00708170)
    float volume = 1, pitch = 1, fade_in = 0;   // seconds
    Group group = kEffects;
    bool repeats = false;
};

class SoundPlayer {
 public:
    explicit SoundPlayer(audio::Mixer& mixer);
    ~SoundPlayer();
    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    void start(data::Bytes limits);             // 0x0051CE14

    // A class's or a level's effect, before it can be heard. Whoever loads one unloads it. False: no such file.
    bool load(resource::ResourceManager& from, const StringId& file);   // 0x001B1A7C
    // It goes with the last who loaded it; one that is still heard then stays until end_all. False: it isn't loaded.
    bool unload(const StringId& file);          // 0x0051C578
    // What waits to be forgotten goes. `also_heard`: every effect ends; else those that are heard go on. `and_files`: they end too, and every file is forgotten.
    void end_all(bool also_heard, bool and_files);   // 0x001511E0

    SoundId begin(const Effect& what, float now);   // the same everywhere. `now`: the game's clock. 0: refused. 0x0016C948
    // At a place: whole up to `near`, gone from `far` on. With `far` below `near` it is the same everywhere. 0x001B1CA8
    SoundId begin_at(const Effect& what, const Vector3& at, float near, float far, float now);
    bool is_heard(SoundId sound) const;         // 0x001D8DAC
    struct Sound;
    const Sound* look_at(SoundId sound) const;  // null when it isn't heard. 0x00213E68, 0x00213E78, 0x00217CB4, 0x005CC710, 0x005E3620, 0x001BEC00
    uint32_t heard_of(const StringId& file) const;   // how many play it. 0x005CC75C
    const Vector3& ear() const { return m_ear; }     // 0x005CC728
    void stop(SoundId sound);                   // at once. 0x001B237C, 0x001B1A3C
    void fade_out(SoundId sound, float seconds, float after = -1);   // after: how long it is still whole; below 0: not at all. 0x001E490C
    void set_volume(SoundId sound, float volume);   // 0x0019BB6C
    void set_pitch(SoundId sound, float pitch);     // 0x0019BC68
    void set_pitch_of_all(float pitch) { m_pitch = pitch; }   // 0x0051D2DC
    void keep_pitch(SoundId sound);                 // whatever the pitch of all is. 0x0059774C
    void set_place(SoundId sound, const Vector3& at);   // 0x0019BC04
    void set_reach(SoundId sound, float near, float far);   // 0x001E9B58

    bool is_silent(Group group) const { return m_silent >> group & 1; }
    float group_volume(Group group) const { return m_groups[group].now; }   // +0x1D70
    void set_group_volume(Group group, float volume, float seconds);   // 0x0013AF84
    void hold_groups(uint32_t groups, bool held);     // a bit for each: they stand still. 0x001274E8
    void silence_groups(uint32_t groups, bool silent);   // 0x001510D8
    void set_master_volume(float volume);       // 0x0051D37C
    void set_loudness(float all, float music, float effects);   // ours alone: the player's own, 1 is as the game has it. Effects: all that isn't music
    void muffle(int32_t hertz, float seconds);  // a low-pass over effects and surroundings; -1: none. 0x0051D560
    // Where it is heard from, where it looks, and which way is up there. 0x001B2090
    void place_ear(const Vector3& at, const Vector3& looks_at, const Vector3& up);

    StreamPlayer& streams() { return m_streams; }
    const StreamPlayer& streams() const { return m_streams; }
    uint32_t streams_at_once(Group group) const { return m_groups[group].streams; }                // 0x0013AF74
    float group_share(Group group) const { return m_groups[group].now * m_groups[group].by_music * (group == kMusic ? m_loud_music : m_loud_effects); }
    int32_t muffling(Group group) const { return m_muffled >> group & 1 ? m_filter : kUnfiltered; }   // hertz

    void frame(float delta);                    // before each frame of the mixer's: the groups' volumes and the streams. 0x00597A60
    void step(float delta);                     // 0x0051D620
    bool m_goes_on = true;                      // +0x1EE6: no loading screen is up. Else a step only clears away what is over

    void (*on_not_loaded)(const StringId& file) = nullptr;   // ours alone, for the log: it was asked for in vain
    // For tests and the ones who look: how many are heard.
    size_t heard() const { return m_heard.size(); }

    struct Loaded;
    struct Sound {                              // 100 bytes at 0x00771F20 + n * 100
        int32_t voice = -1;                     // +0x00
        Vector3 at{0, 0, 0};                    // +0x04
        float volume = 1, volume_kept = 1;      // +0x10, +0x14: what it has again once its group isn't silent
        // +0x18 not kept, 4 bytes: 1, which nothing was found to read
        float far = 2000, near = 500;           // +0x1C, +0x20
        float pitch = 1;                        // +0x24
        const Loaded* file = nullptr;           // +0x28
        // +0x2C not kept, 4 bytes: its name
        float fading_in = 0, fading_out = 0;    // +0x30, +0x34: how long so far
        float fade_in = 0, fade_out = 0;        // +0x38, +0x3C: seconds
        float whole = 0, length = 0;            // +0x40, +0x44: how long it was heard, and until when; below 0: to its end
        uint32_t group = 0;                     // +0x50
        bool placed = true;                     // +0x54
        bool keeps_pitch = false;               // +0x57
        bool silent = false, held = false;      // +0x58, +0x59
        bool used = false;                      // +0x5A
        uint32_t limited_as = 0;                // +0x5C
    };
    struct Handle {                             // 0x10 bytes each at +0x1F98
        bool used = false;                      // +0x00
        Sound* sound = nullptr;                 // +0x04
        SoundId id = 0;                         // +0x0C
    };
    struct Voice : HeardVoice {                 // 100 bytes each at +0x04, whose +0x00 is the mixer's voice
        audio::BufferStatus status[2] = {audio::BufferStatus::Done, audio::BufferStatus::Done};   // +0x15, +0x2D: the whole one, and the loop's
        Vector3 at{0, 0, 0};                    // +0x34
        bool placed = false, muffled = false;   // +0x40, +0x42
        float volume = 1, by_distance = 0;      // +0x44, +0x48
        float near = 0, far = 10000;            // +0x4C, +0x50
        bool free = true;                       // +0x55
        bool held = false;                      // +0x60
    };

 private:
    friend struct SoundPlayerLook;              // the tests'
    struct GroupState {
        float loudest = 1, between = 0;         // +0x2130, +0x2160
        uint32_t streams = 0;                   // +0x2178: how many at once
        float last_began = 0;                   // +0x2148
        float now = 1, speed = 0, to = 1;       // +0x1D70, +0x1D88, +0x1DA0
        float by_music = 1;                     // +0x1DB8
    };

    SoundId begin(const Effect& what, const Vector3* at, float near, float far, float now, float volume);
    Handle* new_handle(const Loaded& file);     // 0x001B212C
    Sound* new_sound(const Loaded& file);       // 0x0019BCF0
    bool give_voice(Sound& sound, bool repeats);   // 0x0019C06C
    void take_voice(Sound& sound);              // 0x0019C43C
    void remove(Sound& sound);                  // 0x001B9EC0
    void free_handle(Handle& handle);
    void end(Handle& handle);                   // 0x001CFEDC
    bool heard(const Sound& sound) const;       // 0x001BEC1C
    Handle* find(SoundId sound);
    const Handle* find(SoundId sound) const;
    void set_silent(Sound& sound, bool silent);   // 0x0019BC30
    void step_voices(float delta);              // 0x00598300
    bool place(Sound& sound, Voice& voice);     // 0x00598C94
    bool fade(float delta, Sound& sound, Voice& voice);   // 0x00599D74

    audio::Mixer& m_mixer;
    std::array<Voice, 16> m_voices;             // +0x04
    int m_last_voice = 0;                       // +0x1DD4
    std::vector<Sound*> m_sounds;               // +0x1D40: all that were begun
    std::vector<Sound*> m_heard;                // +0x1D58: those with a voice
    std::array<Sound, 150> m_pool;              // at 0x00771F20
    int m_next_sound = 0;                       // at 0x0070953C
    std::array<Handle, 24> m_handles;           // +0x1F98
    std::vector<Handle*> m_playing;             // +0x2118
    SoundId m_last_id = 1;                      // at 0x0076F370
    SoundLimits m_limits;                       // +0x1F70
    std::array<GroupState, kGroups> m_groups;
    StreamPlayer m_streams;
    uint32_t m_silent = 0, m_held = 0;          // +0x2190, +0x2194
    uint32_t m_muffled = 0;                     // +0x1EF4: the groups that the low-pass is over
    int32_t m_filter = 16000, m_filter_from = 16000, m_filter_to = 16000;   // +0x1EF8, +0x1EFC, +0x1F00: hertz
    float m_filter_seconds = 0, m_filter_time = 0;   // +0x1F04, +0x1F08
    float m_master = 0.95f, m_heard_master = 0;      // +0x1D34, +0x1D38
    float m_loud = 1, m_loud_music = 1, m_loud_effects = 1;   // ours alone: set_loudness
    float m_pitch = 1;                          // +0x1D3C: of every effect but those that keep theirs
    Vector3 m_ear{0, 0, 0}, m_ear_side{1, 0, 0};   // +0x1CF8, +0x1D1C
    resource::ResourceManager* m_resources = nullptr;   // the original asks for the one manager
    std::vector<std::unique_ptr<Loaded>> m_files;   // +0x21A4, by the name, and what each file says (+0x1CD0)
    std::vector<std::unique_ptr<Loaded>> m_leaving;   // +0x21F8: unloaded, but still heard then
};

}  // namespace msr::sound
