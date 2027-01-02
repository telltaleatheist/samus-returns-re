// What a place sounds like by itself: wind, water, machines. Each sub-area names one of its level's (.bmses). docs/audio.md, "The surroundings".
// A part of the object at 0x0076F28C, whose look is in graphics/surroundings.h and whose music in level_music.h.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/data/pack_files.h"

namespace msr::game {

struct HowHeard {                                    // 0x14 bytes, as in the file
    float m_fade_in = 0;                             // +0x00, seconds
    float m_fade_out = 0;                            // +0x04
    float m_wait = 0;                                // +0x08, before it begins
    float m_volume = 0;                              // +0x0C
    int32_t m_reverb = 0;                            // +0x10, below 0: none. No place on the cartridge gives one
};

struct SurroundingSound {                            // 0x38 bytes
    struct After {
        StringId m_name;
        HowHeard m_how;
    };
    StringId m_name;                                 // +0x00
    StringId m_file;                                 // +0x04, may be empty: silence
    HowHeard m_how;                                  // +0x08
    std::vector<After> m_after;                      // +0x1C, +0x20: how it comes after some others
};

struct SurroundingSounds {
    std::vector<SurroundingSound> all;               // of the level's part, at its +0x18
    const SurroundingSound* now = nullptr;           // +0x1D4
    bool is_on = true;                               // +0x1E2
    bool is_held = false;                            // +0x1E6: what is chosen waits
    const SurroundingSound* waits = nullptr;         // +0x1EC
};
extern SurroundingSounds g_surrounding_sounds;

void forget_surrounding_sounds();                    // another level's files are read. In 0x0014B4CC
bool read_surrounding_sounds(data::Bytes file);      // false for a damaged one, of which nothing stays. 0x001657E0
// Nothing when it is in use already, but for `again`. One that the level doesn't have: silence, in the time of the one before. 0x0016477C
void choose_surrounding_sound(const StringId& name, bool again);
void hold_surrounding_sounds(bool held);             // in 0x00365BCC
void drop_hold_of_surrounding_sounds();              // and what waits isn't begun. In 0x00145B90
void begin_surrounding_sound_again();                // 0x001BCEF0
void end_surrounding_sound(bool at_once);            // it stays the one that is chosen. 0x001BCF10
void turn_surrounding_sounds(bool on);               // 0x00365CA4
void pause_surrounding_sounds(bool paused);          // in 0x0022FCC0
void set_surrounding_volume(float volume);           // a share of what each has or goes to. In 0x0023784C

// A scene's own files among them, which are none of the level's.
void begin_surrounding_stream(const StringId& file, float volume, float fade_in, bool repeats);   // in 0x0035A238
void end_surrounding_streams(float seconds);         // and whatever else is heard there. In 0x00358D80

}  // namespace msr::game
