#include "game/graphics/draw.h"

#include "game/graphics/color_mixing.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/fog.h"
#include "game/graphics/texture_units.h"
#include "game/graphics/vertex_numbers.h"

namespace msr::game {

IndexBufferChoice g_index_buffer;
VertexFormatChoice g_vertex_format;
gfx::Draw g_last_draw;
gfx::DrawSettings g_told;
gfx::Renderer* g_renderer = nullptr;

namespace {

void draw_now(const gfx::Draw& draw) {
    if (g_renderer)
        g_renderer->draw(g_told, draw);
    g_told.changed = 0;
    g_told.numbers.loops_changed = 0;
    for (uint32_t& rows : g_told.numbers.rows_changed)
        rows = 0;
}

// 0x0054AF38
void draw_current(const VertexFormat* format, const IndexBuffer* indices) {
    VertexFormatChoice& choice = g_vertex_format;
    if (choice.m_last_drawn != format || choice.m_last_indices != indices) {
        g_last_draw = {indices->m_indices, indices->m_count, !indices->m_narrow};
        choice.m_last_drawn = format;
        choice.m_last_indices = indices;
        choice.m_changed = false;
    }
    draw_now(g_last_draw);
}

}  // namespace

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

bool tell_changes() {
    DrawRequest& request = g_draw_request;
    const VertexFormat* format = g_vertex_format.m_current;
    const IndexBuffer* indices = g_index_buffer.m_current;
    if (!format || !indices || format->m_bytes == 0 || indices->m_bytes == 0 || indices->m_count == 0)
        return false;
    if (request.m_kept) {
        if (request.m_kept_told != request.m_kept) {
            tell_material_state(*request.m_kept, g_told);
            request.m_kept_told = request.m_kept;
        }
        if (request.m_state_changed) {
            tell_depth_range(g_draw_state, g_told);
            tell_depth(g_draw_state, g_told);
            request.m_state_changed = false;
        }
        if (request.m_viewport_changed) {
            tell_viewport(g_told);
            request.m_viewport_changed = false;
        }
        if (request.m_blend_changed)
            tell_blend_rule(g_draw_state, g_told);
        request.m_blend_changed = false;
    } else {
        tell_state_and_viewport();
    }
    tell_textures(g_told);
    tell_mixing(g_told);
    tell_fog(g_told);
    tell_switches(g_told);
    return true;
}

void tell_state_and_viewport() {
    DrawRequest& request = g_draw_request;
    if (request.m_viewport_changed) {
        tell_viewport(g_told);
        request.m_viewport_changed = false;
    }
    if (request.m_state_changed) {
        tell_state(g_draw_state, g_told);
        request.m_state_changed = request.m_blend_changed = false;
    }
}

void draw(bool again) {
    if (again) {
        draw_now(g_last_draw);
        return;
    }
    const IndexBuffer* indices = g_index_buffer.m_current;
    if (indices->m_count != 0)
        draw_current(g_vertex_format.m_current, indices);
}

}  // namespace msr::game
