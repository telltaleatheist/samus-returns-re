// Where the sprites and the effects' particles of a frame lie before they are drawn: four corners each, and the indices that make two triangles of them.
#pragma once
#include <cstdint>

namespace msr::game {

struct QuadBuffers {
    static constexpr uint32_t kQuads = 0x400, kCornerBytes = 36;

    void start();                               // @ 0x00154228
    void end();                                 // ours
    void next_frame();                          // @ 0x00172950, once a frame is shown

    uint16_t* m_indices;                        // +0x00, 0 1 2, 2 1 3, and on
    uint8_t* m_corners;                         // +0x04, the one of m_all_corners in use
    uint32_t m_first;                           // +0x08
    uint32_t m_used;                            // +0x0C
    uint32_t m_frame = 1;                       // +0x10, counted; what was never drawn has 0
    uint16_t* m_all_indices;                    // +0x14
    uint8_t** m_all_corners;                    // +0x18, two, so that one can be filled while the other is drawn
    uint32_t m_in_use;                          // +0x1C, which of the two
};
extern QuadBuffers g_quads;                     // @ 0x00764834

}  // namespace msr::game
