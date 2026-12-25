#include "game/graphics/draw.h"

#include <algorithm>
#include <iterator>

#include "game/graphics/color_mixing.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/fog.h"
#include "game/graphics/lights.h"
#include "game/graphics/pixel_settings.h"
#include "game/graphics/texture_units.h"
#include "game/graphics/vertex_numbers.h"

namespace msr::game {

gfx::Draw g_last_draw;
gfx::DrawSettings g_told;
gfx::Renderer* g_renderer = nullptr;

namespace {

void draw_now(const gfx::Draw& draw) {
    g_told.touch_screen = g_draw_request.m_screen == 2;   // the original tells it when the screen is chosen, not with the viewport
    if (g_renderer)
        g_renderer->draw(g_told, draw);
    g_told.changed = 0;
    g_told.numbers.loops_changed = 0;
    for (uint32_t& rows : g_told.numbers.rows_changed)
        rows = 0;
}

void draw_current(const VertexFormat* format, const IndexBuffer* indices) {
    VertexFormatChoice& choice = g_vertex_format;
    if (choice.m_last_drawn != format || choice.m_last_indices != indices) {
        g_last_draw = {indices->m_indices, indices->m_count, !indices->m_narrow};
        choice.m_last_drawn = format;
        choice.m_last_indices = indices;
        if (choice.m_changed && format->m_kept) {
            std::copy(std::begin(format->m_kept->inputs), std::end(format->m_kept->inputs), g_told.inputs);
            g_told.changed |= gfx::kVertices;
        }
        choice.m_changed = false;
    }
    draw_now(g_last_draw);
}

}  // namespace

void restart_settings() {
    set_vertex_format(nullptr);   // @ 0x001B49BC
    restart_index_buffer();
    restart_textures();
    restart_program();
    restart_mixing();
    restart_lights();
    restart_fog();
    restart_state();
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
    tell_pixels();
    tell_fog(g_told);
    tell_switches(g_told);
    return true;
}

void tell_pixels() {
    if (!g_kept_mixing.m_current)
        tell_light_tables(g_told);
    tell_mixing(g_told);
    const VertexProgram* const program = g_program_choice.m_current;
    if (program && program->m_pixels->m_lit)   // FIX (A): without a program the original reads through null
        tell_light_colors(g_told);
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

void draw_as_set() {
    if (g_vertex_format.m_current && g_index_buffer.m_current)   // FIX (A): the original reads through null
        draw_current(g_vertex_format.m_current, g_index_buffer.m_current);
}

}  // namespace msr::game
