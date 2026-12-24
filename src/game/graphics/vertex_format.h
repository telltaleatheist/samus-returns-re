// Vertices in memory and how a program's inputs are read from them, and the indices that say which are drawn.
#pragma once
#include <cstdint>

#include "platform/gfx/draw_settings.h"

namespace msr::game {

struct VertexProgram;

// What a vertex holds. The order is the format's and the shader files'.
enum VertexUse { kPlace, kNormal, kTexture0, kTexture1, kTexture2, kColor, kJoints, kJointWeights, kTangent, kVertexUses };

struct VertexAttribute {
    uint32_t m_use;            // +0x00
    const uint8_t* m_data;     // +0x04, the first vertex's
    uint32_t m_bytes;          // +0x08, all vertices'
    uint8_t m_numbers;         // +0x0C, the kind of number (0 to 3), and above it how many less one
    // +0x10 not kept, 8 bytes: its place in a pool
};

// What a format gives the program it was last chosen with. The original keeps the commands.
struct KeptInputs {
    gfx::VertexInput inputs[12];
    const uint8_t* data;           // the format's, as it was
    uint8_t places[kVertexUses];   // the inputs that have data, in the format's order
    uint8_t count;
};

enum BufferFlags : uint32_t {
    kNotKept = 1,          // the original's allocator is told; nothing else reads it
    kOwnsData = 2,
    kInterleaved = 4,      // one vertex after another; without it each attribute lies by itself
};

struct VertexFormat {
    uint8_t* m_data;                   // +0x00
    uint32_t m_count;                  // +0x04, attributes
    uint32_t m_bytes;                  // +0x08
    // +0x0C not kept, 4 bytes: its place in a pool
    uint32_t m_flags;                  // +0x10, of BufferFlags
    uint32_t m_uses;                   // +0x14, a bit for each attribute it has
    VertexAttribute* m_attributes[kVertexUses];   // +0x18, by VertexUse
    const VertexProgram* m_program;    // +0x3C, the one m_kept is for
    KeptInputs* m_kept;                // +0x40
    // +0x44 not kept, 4 bytes: how long the commands are
    bool m_moved;                      // +0x48, the data lies elsewhere than m_kept says
};

struct IndexBuffer {
    const void* m_indices;   // +0x00
    uint32_t m_bytes;        // +0x04
    // +0x08 not kept, 4 bytes: the address for the chip
    uint32_t m_count;        // +0x0C, how many to draw
    bool m_narrow;           // +0x10, 8-bit indices
    uint8_t m_kind;          // +0x14, nothing ported reads it
    uint32_t m_flags;        // +0x18, of BufferFlags
    // +0x1C not kept, 4 bytes: its place in a pool
    uint32_t m_held;         // +0x20, how many there are
    int32_t m_limit;         // +0x24, draw so many instead; -1: all
};

struct IndexBufferChoice {
    const IndexBuffer* m_current;   // +0x04
    uint32_t m_bytes_used;          // +0x08, this frame
    uint32_t m_most_bytes_used;     // +0x0C
};

struct VertexFormatChoice {
    bool m_changed;                       // +0x00
    const VertexFormat* m_last_drawn;     // +0x14
    const IndexBuffer* m_last_indices;    // +0x18
    const VertexFormat* m_current;        // +0x1C
};

extern IndexBufferChoice g_index_buffer;    // @ 0x007645C8
extern VertexFormatChoice g_vertex_format;  // @ 0x00764730

// With kOwnsData the bytes are copied, or left as they are when `data` is null.
VertexFormat* make_vertices(uint32_t bytes, const void* data, uint32_t flags);   // @ 0x001B4AD0
void free_vertices(VertexFormat* format);                                        // @ 0x00193518
// `numbers`: the kind of number in the low half, how many in the high one. `offset` is the attribute's place in the data.
void set_attribute(VertexFormat* format, VertexUse use, uint32_t offset, uint32_t numbers, const void* data, uint32_t bytes);   // @ 0x00193768
void settle_vertices(VertexFormat* format);                                      // @ 0x0019366C, after the data has moved
void set_vertex_format(VertexFormat* format);                                    // @ 0x001B49C4

IndexBuffer* make_indices(uint32_t bytes, const void* data, uint32_t flags);     // @ 0x001B488C
void free_indices(IndexBuffer* buffer);                                          // @ 0x00193478
void set_indices(IndexBuffer* buffer, uint32_t count, uint32_t numbers, const void* data);   // @ 0x001B493C, 16-bit ones
void set_index_buffer(IndexBuffer* buffer);                                      // @ 0x001B4830
void restart_index_buffer();                                                     // @ 0x0054A460, at the start of a frame

}  // namespace msr::game
