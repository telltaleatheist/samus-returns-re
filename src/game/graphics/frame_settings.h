// The settings that every frame starts with. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/color_mixing.h"

namespace msr::game {

// The part of the drawing object (the pointer at 0x0076F348) that a frame's start tells. The values are its constructor's (0x0013F254).
struct FrameSettings {
    void tell() const;                       // @ 0x0013F084

    float m_speed = 1.0f;                    // +0x08, the scene's: 0 while it is paused
    float m8B70 = 1.0f;                      // +0x8B70
    float m_fog_color[3] = {};               // +0x8C34
    float m_fog_start = 0.0f;                // +0x8C44, both as fractions
    float m_fog_end = 0.0f;                  // +0x8C48
    float m_light[3] = {};                   // +0x8C58, what falls on everything alike
    Rgba m_fourth_color = {0, 0, 0, 255};    // +0xCF11, for the constant colors of these numbers
    Rgba m_fifth_color = {0, 0, 0, 255};     // +0xCF15
    Rgba m_third_color = {0, 0, 0, 0};       // +0xCF19
};

struct FrameStart {
    bool m_clears_pictures = true;           // +0x00, once, at the first frame
    float m_brightness = 1.0f;               // +0x08, of the light above
};
extern FrameStart g_frame_start;             // @ 0x0070AE50

struct AllLight {
    static constexpr uint32_t k3dsSize = 3;

    uint8_t m_color[3];                      // +0x00
};
extern AllLight g_all_light;                 // @ 0x0079F084, what lit materials are told
extern float g_76488C;                       // @ 0x0076488C

}  // namespace msr::game
