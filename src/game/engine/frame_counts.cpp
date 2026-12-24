#include "game/engine/frame_counts.h"

#include <bit>

#include "crt/arm_float.h"

namespace msr::game {

using crt::canonical;

FrameCounts g_frame_counts;

// Left out: the free memory it asks the heap for and then drops, and an object it makes at the first call (*0x0076F2F8).
void count_frame(float elapsed_seconds) {
    FrameCounts& counts = g_frame_counts;
    counts.m_seconds = canonical(counts.m_seconds + elapsed_seconds);
    counts.m_rate = crt::to_u32(elapsed_seconds > 0.0f ? 1.0f / elapsed_seconds : 0.0f);
    ++counts.m_counted;
    if (std::bit_cast<int32_t>(counts.m_seconds) > 0x3F800000) {   // more than 1 s
        counts.m_average_rate = canonical(static_cast<float>(counts.m_counted) / counts.m_seconds);
        counts.m_seconds = 0.0f;
        counts.m_counted = 0;
    }
}

}  // namespace msr::game
