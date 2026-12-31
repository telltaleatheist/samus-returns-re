// The light that goes along with Samus. By the place's look it is black, everywhere. docs/graphics.md, "The light that follows Samus".
#pragma once
#include <cstdint>

#include "game/graphics/light_in_pass.h"

namespace msr::game {

struct Surroundings;

// What the light is held by.
struct PlayerLight {
    static constexpr uint32_t k3dsSize = 0x1B8;

    PlayerLight() { m_object.set_shape(LightInPass::kPoint); }   // @ 0x00154B90

    // +0x00 not kept, 8 bytes: its class, and the file it is from, which it has none of
    uint32_t m_marks = 0x0E09F001;    // +0x08
    // +0x0C not kept, 8 bytes: what kind it is once more, and itself
    LightInPass m_object;             // +0x14
    // +0xF4 not kept, 196 bytes: its item once more, and what it could hang on
};

extern Vector3 g_player_light_place;     // @ 0x00770788
extern float g_player_light_stepped;     // @ 0x00704D3C, when it last took a step, in seconds since the start

void step_player_light(Surroundings& around, float delta, const Vector3* her, float now);   // @ 0x00120964. It is made in the first step with a player
void delete_player_light(Surroundings& around);   // the original has it to the end

// Of g_surroundings' light. Without one the first two do nothing, the others give false.
void color_player_light(const float (&colors)[3][4]);         // in 0x001355BC: its color, and the two of its highlights
void set_player_light_range(float nearest, float farthest);   // in 0x001357C4
bool player_light_colors(float (&colors)[3][4]);              // in 0x001A9B68
bool player_light_range(float (&range)[2]);                   // in 0x001A9E1C, the lesser first

}  // namespace msr::game
