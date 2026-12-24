// One frame of the game: its order is the order everything happens in. docs/main-loop.md, "A frame".
#pragma once
#include <cstdint>

namespace msr::game {

struct FrameCounts {
    uint32_t m_rate;            // +0x00, frames a second by the last frame alone
    float m_average_rate;       // +0x04, over the last second or so
    float m_seconds;            // +0x08, since that average
    uint32_t m_counted;         // +0x0C, frames since that average
    uint32_t m_frames;          // +0x10, frames in which the game ran
    float m_garbage_seconds;    // +0x14
};

extern FrameCounts g_frame_counts;   // @ 0x007045F8

bool run_frame();                           // @ 0x001099AC
void draw_frame(float delta);               // @ 0x00112B80
void count_frame(float elapsed_seconds);    // @ 0x00112C1C

}  // namespace msr::game
