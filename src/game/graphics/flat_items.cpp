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
void fit_to_view(Matrix& matrix, const Drawer& drawer) {
    float shape = crt::canonical(drawer.m_view_width / drawer.m_view_height);
    if (crt::le_or_nan(shape, 0.0f))
        shape = 1.6666666f;   // @ 0x001B2650
    matrix = product(scale_matrix(1.0f, shape, 1.0f), matrix);
    matrix.rows[1][3] = -matrix.rows[1][3];
}

// The settings that items with the same look share. True when they are other ones than the last item's.
template <typename Item>
bool set_look(Drawer& drawer, const Item& item) {
    if (drawer.m_look == item.m_look)
        return false;
    set_blend_equation(item.m_blend_equation);
    set_blend_factors(item.m_blend_source, item.m_blend_target);
    const int filter = item.m_smooth ? 2 : 1;
    set_texture_magnify(0, filter);
    set_texture_minify(0, filter);
    drawer.m_look = item.m_look;
    return true;
}

template <typename Item>
void set_shape(const Item& item) {
    set_vertex_format(item.m_vertices[item.m_vertices_now]);
    set_index_buffer(item.m_indices);
}

void set_color(const uint8_t (&color)[4]) { set_mix_color(0, color[0], color[1], color[2], color[3]); }

void set_place(const Drawer& drawer, ScreenPicture& picture) {
    const Matrix& matrix = settle(picture, drawer);
    if (drawer.m_numbers.m_flat_place)   // FIX (A): the original reads through null
        set_matrix(*drawer.m_numbers.m_flat_place, matrix.rows, g_told);
}

// On the touch screen a picture tells only what pictures change.
void draw_on_touch_screen(Drawer& drawer, ScreenPicture& picture) {
    const bool first = drawer.m_look == -1;
    if (first)
        drop_kept_state();
    const bool changed = set_look(drawer, picture) || first;
    set_texture(0, picture.m_texture);
    set_color(picture.m_color);
    set_mix_color(1, picture.m130 == 1 ? 0 : 255, 0, 0, 0);
    set_place(drawer, picture);
    set_shape(picture);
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
    if (picture.m130 == 1) {
        set_mix_color(1, 255, 0, 0, 0);
        tell_stage_colors(g_told);
    }
    drawer.m_eye = -1;
    ++drawer.m_draws;
}

// What a sprite and a text do alike.
template <typename Item>
const Matrix& settle_placed(Item& item, const Drawer& drawer) {
    if (!item.m_settled) {
        item.m_settled = true;
        item.m_on_screen = place_and_scale(item.m_place, item.m_scale);
        fit_to_view(item.m_on_screen, drawer);
    }
    return item.m_on_screen;
}

template <typename Item>
void draw_placed(Drawer& drawer, Item& item) {
    set_look(drawer, item);
    set_texture(0, item.m_texture);
    if (drawer.m_numbers.m_flat_place)
        set_matrix(*drawer.m_numbers.m_flat_place, settle(item, drawer).rows, g_told);
    const VertexProgram* program = g_program_choice.m_current;
    if (program && program->m_pixels->m_takes_color)   // FIX (A): without a program the original reads through null
        set_color(item.m_color);
    set_shape(item);
    draw_item(drawer, false);
}

}  // namespace

const Matrix& settle(ScreenPicture& picture, const Drawer& drawer) {
    if (!picture.m_settled) {
        picture.m_settled = true;
        picture.m_on_screen = picture.m_place;
        fit_to_view(picture.m_on_screen, drawer);
    }
    return picture.m_on_screen;
}

const Matrix& settle(FlatSprite& sprite, const Drawer& drawer) { return settle_placed(sprite, drawer); }
const Matrix& settle(FlatText& text, const Drawer& drawer) { return settle_placed(text, drawer); }

void draw_item(Drawer& drawer, bool told) {
    if (!told && !tell_changes())
        return;
    ++drawer.m_draws;
    draw(false);
    drawer.m_eye = -1;
}

void draw_screen_picture(Drawer& drawer, ScreenPicture& picture) {
    if (picture.m_hidden)
        return;
    if (g_draw_request.m_screen == kTouchScreen) {
        draw_on_touch_screen(drawer, picture);
        return;
    }
    set_look(drawer, picture);
    set_texture(0, picture.m_texture);
    set_place(drawer, picture);
    set_color(picture.m_color);
    if (picture.m130 == 1)
        set_mix_color(1, 0, 0, 0, 0);
    set_shape(picture);
    if (!picture.m_per_eye || picture.m_shown_to == ShownTo::kBothEyes)
        draw_item(drawer, false);
    if (picture.m130 == 1)
        set_mix_color(1, 255, 0, 0, 0);
}

void draw_sprite(Drawer& drawer, FlatSprite& sprite) { draw_placed(drawer, sprite); }
void draw_text(Drawer& drawer, FlatText& text) { draw_placed(drawer, text); }

}  // namespace msr::game
