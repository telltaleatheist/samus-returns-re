#include "game/graphics/quad_buffers.h"

namespace msr::game {

QuadBuffers g_quads;

void QuadBuffers::start() {
    m_all_indices = new uint16_t[kQuads * 6];
    m_all_corners = new uint8_t*[2];
    for (uint32_t i = 0; i < kQuads; ++i) {
        const uint16_t first = static_cast<uint16_t>(i * 4);
        uint16_t* const index = m_all_indices + i * 6;
        index[0] = first;
        index[1] = index[4] = static_cast<uint16_t>(first + 1);
        index[2] = index[3] = static_cast<uint16_t>(first + 2);
        index[5] = static_cast<uint16_t>(first + 3);
    }
    for (int i = 0; i < 2; ++i)
        m_all_corners[i] = new uint8_t[kQuads * 4 * kCornerBytes];
    m_indices = m_all_indices;
    m_corners = m_all_corners[m_in_use];
    m_first = m_used = 0;
}

void QuadBuffers::next_frame() {
    m_in_use = (m_in_use + 1) & 1;
    m_indices = m_all_indices;
    m_corners = m_all_corners[m_in_use];
    m_first = 0;
    ++m_frame;
}

void QuadBuffers::end() {
    if (m_all_corners)
        for (int i = 0; i < 2; ++i)
            delete[] m_all_corners[i];
    delete[] m_all_corners;
    delete[] m_all_indices;
    *this = {};
}

}  // namespace msr::game
