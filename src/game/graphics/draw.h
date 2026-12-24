// A draw: what changed since the last one goes to the renderer, then the draw itself. docs/graphics.md, "Where our
// renderer plugs in".
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct IndexBuffer {
    const void* m_indices;   // +0x00
    uint32_t m_bytes;        // +0x04
    // +0x08 not kept, 4 bytes: the address for the chip
    uint32_t m_count;        // +0x0C, how many to draw
    bool m_narrow;           // +0x10, 8-bit indices
};

struct IndexBufferChoice {
    const IndexBuffer* m_current;   // +0x04
    uint32_t m_bytes_used;          // +0x08, this frame
    uint32_t m_most_bytes_used;     // +0x0C
};

// How vertices lie in memory. Its attributes aren't ported.
struct VertexFormat {
    uint32_t m_bytes;        // +0x08
    // +0x3C not kept, 12 bytes: its commands
};

struct VertexFormatChoice {
    bool m_changed;                       // +0x00
    const VertexFormat* m_last_drawn;     // +0x14
    const IndexBuffer* m_last_indices;    // +0x18
    const VertexFormat* m_current;        // +0x1C
};

extern IndexBufferChoice g_index_buffer;    // @ 0x007645C8
extern VertexFormatChoice g_vertex_format;  // @ 0x00764730
extern gfx::Draw g_last_draw;               // told again for the other eye; the original keeps its commands, at 0x007C2678
extern gfx::DrawSettings g_told;            // what the renderer was told, all of it
extern gfx::Renderer* g_renderer;

void set_index_buffer(IndexBuffer* buffer);   // @ 0x001B4830
void restart_index_buffer();                  // @ 0x0054A460, at the start of a frame

// @ 0x005497F8. False when there is nothing to draw.
bool tell_changes();

// The parts of the sprites' own path (0x0058BFA0): on the touch screen it tells only what a sprite changes.
void tell_state_and_viewport();               // @ 0x0054A180

// @ 0x0054B044. `again`: the last draw once more, for the other eye. Indices that changed in place while the format and
// the buffer stayed the same are drawn as they were counted the first time, as in the original.
void draw(bool again);

}  // namespace msr::game
