#include "game/graphics/vertex_format.h"

#include <cstring>

#include "game/graphics/vertex_numbers.h"

namespace msr::game {

IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;

namespace {

constexpr uint32_t kNumberBytes[] = {1, 1, 2, 4};

uint32_t round_up(uint32_t n, uint32_t to) { return (n + to - 1) & ~(to - 1); }

gfx::VertexInput with_data(const VertexAttribute& a, const uint8_t* data, uint32_t stride, uint32_t bytes) {
    return {static_cast<uint8_t>((a.m_numbers >> 2) + 1), static_cast<uint8_t>(a.m_numbers & 3), data, stride, bytes, {0, 0, 0, 1}};
}

// What an input gets for a use that the format lacks.
gfx::VertexInput without_data(int use) {
    auto constant = [](uint8_t count, float x, float y, float z, float w) { return gfx::VertexInput{count, 3, nullptr, 0, 0, {x, y, z, w}}; };
    switch (use) {
    case kPlace: return constant(4, 0, 0, 0, 0);
    case kNormal: return constant(3, 0, 1, 0, 1);
    case kTexture0: case kTexture1: case kTexture2: return constant(2, 0, 0, 0, 1);
    case kColor: return constant(4, 1, 1, 1, 1);
    case kJoints: return constant(3, 0, 0, 0, 1);
    case kJointWeights: return constant(3, 1, 0, 0, 1);
    default: return {};
    }
}

// The program's input for a use, null when it takes none.
gfx::VertexInput* input_for(const VertexProgram* program, int use, KeptInputs& kept) {
    if (!program)
        return nullptr;
    const ProgramNumber& number = program->m_shader->m_inputs[use];
    return number.m_name && number.m_place < 12 ? &kept.inputs[number.m_place] : nullptr;   // FIX (A): there are 12
}

// Gives each attribute its input: `data_of` says where an attribute lies.
template <class DataOf> void give_inputs(const VertexFormat& format, const VertexProgram* program, KeptInputs& kept, DataOf data_of) {
    for (int use = 0; use < kVertexUses; ++use) {
        gfx::VertexInput* const input = input_for(program, use, kept);
        if (!input)
            continue;
        const VertexAttribute* const attribute = format.m_attributes[use];
        if (!attribute) {
            if (use != kTangent)
                *input = without_data(use);
            continue;
        }
        *input = data_of(*attribute);
        kept.places[kept.count++] = program->m_shader->m_inputs[use].m_place;
    }
}

// @ 0x001D2ADC and what it calls: 0x001E2540, 0x001E2670, 0x001FB0C0
void give_apart(const VertexFormat& format, const VertexProgram* program, KeptInputs& kept) {
    give_inputs(format, program, kept, [](const VertexAttribute& a) {
        const uint32_t size = kNumberBytes[a.m_numbers & 3];
        return with_data(a, a.m_data, size * ((a.m_numbers >> 2) + 1), a.m_bytes);
    });
}

// @ 0x001D28E4 and what it calls: 0x001E2708, 0x001E2670, 0x001FB0C0. Where an attribute lies follows from those before
// it. One the program has no input for counts as a single byte at the start, so the others are then read from the wrong
// place, as in the original.
void give_interleaved(const VertexFormat& format, const VertexProgram* program, KeptInputs& kept) {
    uint32_t at = 0, widest = 1;
    for (int use = 0; use < kVertexUses; ++use)
        at += format.m_attributes[use] && !input_for(program, use, kept);
    give_inputs(format, program, kept, [&](const VertexAttribute& a) {
        const uint32_t size = kNumberBytes[a.m_numbers & 3];
        at = round_up(at, size);
        widest = size > widest ? size : widest;
        const uint8_t* const data = format.m_data + at;
        const uint32_t left = at < format.m_bytes ? format.m_bytes - at : 0;
        at += size * ((a.m_numbers >> 2) + 1);
        return with_data(a, data, 0, left);
    });
    for (int i = 0; i < kept.count; ++i)
        kept.inputs[kept.places[i]].stride = round_up(at, widest);
}

}  // namespace

VertexFormat* make_vertices(uint32_t bytes, const void* data, uint32_t flags) {
    auto* const format = new VertexFormat{};
    format->m_bytes = bytes;
    format->m_flags = flags;
    if (flags & kOwnsData) {
        format->m_data = new uint8_t[bytes];
        if (data)
            std::memcpy(format->m_data, data, bytes);
    } else {
        format->m_data = static_cast<uint8_t*>(const_cast<void*>(data));
    }
    return format;
}

void free_vertices(VertexFormat* format) {
    if (!format)
        return;
    VertexFormatChoice& choice = g_vertex_format;
    if (choice.m_current == format) {
        choice.m_current = nullptr;
        choice.m_last_drawn = nullptr;
        choice.m_last_indices = nullptr;
    }
    if (choice.m_last_drawn == format)   // FIX (A): a new one could come to lie where this one was
        choice.m_last_drawn = nullptr;
    for (VertexAttribute* attribute : format->m_attributes)
        delete attribute;
    if (format->m_flags & kOwnsData)
        delete[] format->m_data;
    delete format->m_kept;
    delete format;
}

void set_attribute(VertexFormat* format, VertexUse use, uint32_t offset, uint32_t numbers, const void* data, uint32_t bytes) {
    if (!format)
        return;
    VertexFormat& f = *format;
    VertexAttribute*& slot = f.m_attributes[use];
    if (!slot) {
        slot = new VertexAttribute{};
        slot->m_use = use;
        ++f.m_count;
        f.m_uses |= 1u << use;
    }
    VertexAttribute& attribute = *slot;
    attribute.m_bytes = bytes;
    const auto* const from = static_cast<const uint8_t*>(data);
    offset &= ~3u;
    if (f.m_flags & kInterleaved) {
        if (from && !(f.m_flags & kOwnsData) && f.m_data != from) {
            f.m_data = const_cast<uint8_t*>(from);
            f.m_moved = true;
        }
        attribute.m_data = f.m_data + offset;
    } else if (f.m_flags & kOwnsData) {
        attribute.m_data = f.m_data + offset;
        std::memcpy(f.m_data + offset, from, bytes);
    } else {
        if (attribute.m_data != from)
            f.m_moved = true;
        attribute.m_data = from;
    }
    const uint32_t count = numbers >> 16;
    if (count >= 1 && count <= 4)
        attribute.m_numbers = static_cast<uint8_t>((count - 1) << 2 | 3);   // floats, whatever `numbers` says
}

void settle_vertices(VertexFormat* format) {
    if (!format || !format->m_moved)
        return;
    format->m_moved = false;
    if (!format->m_program)
        return;
    KeptInputs& kept = *format->m_kept;
    if (format->m_flags & kInterleaved) {
        for (int i = 0; i < kept.count; ++i) {
            gfx::VertexInput& input = kept.inputs[kept.places[i]];
            input.data = format->m_data + (static_cast<const uint8_t*>(input.data) - kept.data);
        }
        kept.data = format->m_data;
        return;
    }
    // The original goes through the attributes from the last to the first here, but their inputs lie from the first to the
    // last. With more than one, the addresses change places.
    int i = 0;
    for (int use = kVertexUses - 1; use >= 0; --use) {
        const VertexAttribute* const attribute = format->m_attributes[use];
        if (!attribute || i >= kept.count)   // FIX (A): the original writes on past the last
            continue;
        gfx::VertexInput& input = kept.inputs[kept.places[i++]];
        input.data = attribute->m_data;
        input.bytes = attribute->m_bytes;
    }
}

void set_vertex_format(VertexFormat* format) {
    VertexFormatChoice& choice = g_vertex_format;
    if (choice.m_current == format)
        return;
    if (!format) {
        choice.m_current = nullptr;
        return;
    }
    choice.m_changed = true;
    if (!choice.m_current || choice.m_current->m_uses != format->m_uses) {   // 0x001B4BD8
        choice.m_last_drawn = nullptr;
        choice.m_last_indices = nullptr;
    }
    const VertexProgram* const program = g_program_choice.m_current;
    if (format->m_program != program) {
        if (!format->m_kept)
            format->m_kept = new KeptInputs;
        *format->m_kept = {};
        format->m_kept->data = format->m_data;
        if (format->m_flags & kInterleaved)
            give_interleaved(*format, program, *format->m_kept);
        else
            give_apart(*format, program, *format->m_kept);
        format->m_program = program;   // @ 0x001E552C
        format->m_moved = false;
    }
    choice.m_current = format;
}

IndexBuffer* make_indices(uint32_t bytes, const void* data, uint32_t flags) {
    auto* const buffer = new IndexBuffer{};
    buffer->m_bytes = bytes;
    buffer->m_kind = 3;
    buffer->m_flags = flags;
    buffer->m_indices = data;
    if (flags & kOwnsData) {
        auto* const own = new uint8_t[bytes];
        if (data)
            std::memcpy(own, data, bytes);
        buffer->m_indices = own;
    }
    buffer->m_held = buffer->m_count = bytes / 2;
    buffer->m_limit = -1;
    return buffer;
}

void free_indices(IndexBuffer* buffer) {
    if (!buffer)
        return;
    if (g_vertex_format.m_last_indices == buffer)   // FIX (A): as in free_vertices
        g_vertex_format.m_last_drawn = nullptr;
    if (buffer->m_flags & kOwnsData)
        delete[] static_cast<const uint8_t*>(buffer->m_indices);
    delete buffer;
}

void set_indices(IndexBuffer* buffer, uint32_t count, uint32_t numbers, const void* data) {
    if (!buffer)
        return;
    if (buffer->m_flags & kOwnsData)
        std::memcpy(static_cast<uint8_t*>(const_cast<void*>(buffer->m_indices)), data, size_t{count} * 2);
    else
        buffer->m_indices = data;
    const uint32_t kind = numbers >> 16;
    buffer->m_kind = kind == 2 ? 1 : kind == 3 ? 2 : 3;
    buffer->m_held = count;
    buffer->m_count = buffer->m_limit != -1 ? static_cast<uint32_t>(buffer->m_limit) : count;
    buffer->m_narrow = false;
}

void set_index_buffer(IndexBuffer* buffer) {
    IndexBufferChoice& choice = g_index_buffer;
    if (!buffer) {
        choice.m_current = nullptr;
        return;
    }
    if (choice.m_current == buffer)
        return;
    choice.m_bytes_used += buffer->m_bytes;
    if (choice.m_most_bytes_used < choice.m_bytes_used)
        choice.m_most_bytes_used = choice.m_bytes_used;
    choice.m_current = buffer;
}

void restart_index_buffer() {
    g_index_buffer.m_current = nullptr;
    g_index_buffer.m_bytes_used = 0;
}

}  // namespace msr::game
