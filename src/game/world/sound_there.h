// How it is to sound where the player is, as the level's triggers and areas ask for. Nothing plays any of it yet. docs/triggers.md, "Areas with music or a sound"
#pragma once
#include <cstdint>
#include <deque>
#include <vector>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::game {

// The room and the filter that a trigger asks for. -1: as elsewhere.
struct SoundThere {
    int32_t m_reverb = -1;
    int32_t m_low_pass_filter = -1;                  // reached in 0.2 seconds
    bool operator==(const SoundThere&) const = default;
};
extern SoundThere g_sound_there;                     // ours alone

// The music of an area. The level's own is below it, and is back with its end.
enum class MusicChange : int32_t { kNone = 0, kDefault = 1, kCrossFade = 2 };
struct AreaMusic {
    String m_preset;                                 // empty: no area has any
    MusicChange m_change = MusicChange::kNone;
};
extern AreaMusic g_area_music;                       // ours alone
void begin_area_music(const String& preset, MusicChange change);   // instead of another area's. Nothing by an empty one. Asks 0x001B5CB0
void end_area_music();                               // whichever area's it is. Asks 0x00172CA4

// A sound in a place.
struct AreaSound {
    StringId m_name;
    Vector3 m_at{0, 0, 0};
    float m_volume = 1, m_pitch = 1;
    float m_near = 0, m_far = 0;                     // as far off it is whole, and is gone
    float m_fade_in = 0;                             // seconds
    bool m_repeats = false;
    bool m_everywhere = false;                       // as loud wherever the ear is: the place and the two distances don't count
    uint32_t m_handle = 0;                           // never 0 for one that was asked for
};
struct AreaSoundAsked {
    AreaSound m_sound;
    bool m_ends = false;                             // else it begins
    float m_fade_out = 0;                            // seconds, of one that ends
};
extern std::vector<AreaSound> g_area_loops;          // ours alone: those that repeat and weren't ended
extern std::deque<AreaSoundAsked> g_area_sounds;     // ours alone: the last eight things that were asked for, the newest last
uint32_t begin_area_sound(AreaSound sound);          // its handle. Asks 0x001B1CA8
void move_area_sound(uint32_t handle, const Vector3& to);   // one that repeats. Asks 0x0019BC04
// Nothing for one that was ended. One that is heard once is only known while it is among the last eight. Asks 0x001E490C, or without a fade 0x001B1A3C
void end_area_sound(uint32_t handle, float fade_out);

// Where the level is heard from: between the camera and the player, that share of the way.
extern Vector3 g_ear;                                // +0x1CF8 of the original's sound object
void place_ear(const Vector3& camera, const Vector3& player, float share);   // in 0x0026DBD4

}  // namespace msr::game
