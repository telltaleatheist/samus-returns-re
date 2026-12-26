// The player in water and in what slows as water does. What is counted is the game's, from its +0x124 on. docs/triggers.md, "Water, and what slows"
#pragma once
#include <cstdint>

#include "game/math/vector3.h"

namespace msr::game {

class CEntity;

// Into one more water, there. By the first she and the ball get the actions for water, unless a Gravity Suit is on, and it splashes. Null: no splash. @ 0x00252EDC
void go_into_water(const Vector3* at);
void come_out_of_water(const Vector3* at);           // the actions, and the splash, by the last. @ 0x0015C97C

bool has_gravity_suit(const CEntity& who);           // all of one. Without an inventory too: then nothing slows. Inline in many
void see_what_suit_changes();                        // with the suit nothing slows the player any more. @ 0x0015CB78

bool is_slowed();                                    // the player is. Inline in many
bool is_slowed(const CEntity& who);                  // the player is, and is that one

// How much of its own time the player has while slowed, by who plays, and one through that.
extern float g_slowed_time, g_slowed_time_back;      // @ 0x0075B440, 0x0075B444
void set_slowed_time(float to);                      // @ 0x00203D18

// How it is to sound where the player is, as a trigger asks for. Nothing plays it yet. -1: as elsewhere.
struct SoundThere {
    int32_t m_reverb = -1;
    int32_t m_low_pass_filter = -1;                  // reached in 0.2 seconds
    bool operator==(const SoundThere&) const = default;
};
extern SoundThere g_sound_there;                     // ours alone

}  // namespace msr::game
