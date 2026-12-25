#include "game/graphics/flat_items.h"

#include "crt/arm_float.h"
#include "game/graphics/color_mixing.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/fog.h"
#include "game/graphics/pixel_settings.h"
#include "game/graphics/texture_units.h"

namespace msr::game {

namespace {

constexpr uint8_t kTouchScreen = 2;

// @ 0x00549F9C
void fit_to_view(Matrix& matrix, const Painter& painter) {
    float shape = crt::canonical(painter.m_width / painter.m_height);
    if (crt::le_or_nan(shape, 0.0f))
        shape = 1.6666666f;   // @ 0x001B2650
    matrix = product(scale_matrix(1.0f, shape, 1.0f), matrix);
    matrix.rows[1][3] = -matrix.rows[1][3];
}

// The settings that items with the same look share. True when they are other ones than the last item's.
template <typename Item>
bool set_look(Painter& painter, const Item& item) {
    if (painter.m_look == item.m_look)
        return false;
    set_blend_equation(item.m_blend_equation);
    set_blend_factors(item.m_blend_source, item.m_blend_target);
    const int filter = item.m_smooth ? 2 : 1;
    set_texture_magnify(0, filter);
    set_texture_minify(0, filter);
    painter.m_look = item.m_look;
    return true;
}

template <typename Item>
void set_shape(const Item& item) {
    set_vertex_format(item.m_vertices[item.m_vertices_now]);
    set_index_buffer(item.m_indices);
}

void set_color(const uint8_t (&color)[4]) { set_mix_color(0, color[0], color[1], color[2], color[3]); }

void set_place(const Painter& painter, FlatSprite& sprite) {
    const Matrix& matrix = settle(sprite, painter);
    if (painter.m_place)   // FIX (A): the original reads through null
        set_matrix(*painter.m_place, matrix.rows, g_told);
}

// On the touch screen a sprite tells only what sprites change.
void draw_on_touch_screen(Painter& painter, FlatSprite& sprite) {
    const bool first = painter.m_look == -1;
    if (first)
        drop_kept_state();
    const bool changed = set_look(painter, sprite) || first;
    set_texture(0, sprite.m_texture);
    set_color(sprite.m_color);
    set_mix_color(1, sprite.m130 == 1 ? 0 : 255, 0, 0, 0);
    set_place(painter, sprite);
    set_shape(sprite);
    if (changed) {
        tell_state_and_viewport();
        tell_textures(g_told);
    }
    tell_first_texture(g_told);
    if (first) {
        tell_mixing(g_told);
        tell_fog(g_told);
        tell_switches(g_told);
    } else {
        tell_stage_colors(g_told);
    }
    draw_as_set();
    if (sprite.m130 == 1) {
        set_mix_color(1, 255, 0, 0, 0);
        tell_stage_colors(g_told);
    }
    painter.m_eye = -1;
    ++painter.m_draws;
}

}  // namespace

const Matrix& settle(FlatSprite& sprite, const Painter& painter) {
    if (!sprite.m_settled) {
        sprite.m_settled = true;
        sprite.m_on_screen = sprite.m_place;
        fit_to_view(sprite.m_on_screen, painter);
    }
    return sprite.m_on_screen;
}

const Matrix& settle(FlatText& text, const Painter& painter) {
    if (!text.m_settled) {
        text.m_settled = true;
        text.m_on_screen = place_and_scale(text.m_place, text.m_scale);
        fit_to_view(text.m_on_screen, painter);
    }
    return text.m_on_screen;
}

void draw_item(Painter& painter, bool told) {
    if (!told && !tell_changes())
        return;
    ++painter.m_draws;
    draw(false);
    painter.m_eye = -1;
}

void draw_sprite(Painter& painter, FlatSprite& sprite) {
    if (sprite.m_hidden)
        return;
    if (g_draw_request.m_screen == kTouchScreen) {
        draw_on_touch_screen(painter, sprite);
        return;
    }
    set_look(painter, sprite);
    set_texture(0, sprite.m_texture);
    set_place(painter, sprite);
    set_color(sprite.m_color);
    if (sprite.m130 == 1)
        set_mix_color(1, 0, 0, 0, 0);
    set_shape(sprite);
    if (!sprite.m_per_eye || sprite.m_shown_to == ShownTo::kBothEyes)
        draw_item(painter, false);
    if (sprite.m130 == 1)
        set_mix_color(1, 255, 0, 0, 0);
}

void draw_text(Painter& painter, FlatText& text) {
    set_look(painter, text);
    set_texture(0, text.m_texture);
    if (painter.m_place)
        set_matrix(*painter.m_place, settle(text, painter).rows, g_told);
    const VertexProgram* program = g_program_choice.m_current;
    if (program && program->m_pixels->m_takes_color)   // FIX (A): without a program the original reads through null
        set_color(text.m_color);
    set_shape(text);
    draw_item(painter, false);
}

}  // namespace msr::game
