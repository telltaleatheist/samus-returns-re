#include "game/graphics/flat_pass.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/color_mixing.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/flat_items.h"
#include "game/graphics/fog.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/texture_units.h"

namespace msr::game {

void begin_view(Drawer& drawer, const PassView& view) {
    add_viewport({static_cast<int32_t>(view.m_x), static_cast<int32_t>(view.m_y), static_cast<int32_t>(view.m_width), static_cast<int32_t>(view.m_height)});
    drawer.m_view_nearest = 0.0f;
    drawer.m_view_farthest = 1.0f;
    drawer.m_view_width = static_cast<float>(view.m_width);
    drawer.m_view_height = static_cast<float>(view.m_height);
    drawer.m_view_x = static_cast<float>(view.m_x);
    drawer.m_view_y = static_cast<float>(view.m_y);
    drawer.m_draws = 0;
    set_flat(drawer, false, false);
    drop_kept_textures();
    drop_kept_state();
    drawer.m_material = nullptr;
    g_draw_defaults.m_same_materials = 0;
    const float by_w = drawer.m_fog ? crt::canonical(1.0f / crt::canonical(drawer.m_fog_end * drawer.m8C54)) : 0.0f;
    set_fog(drawer.m_fog);
    set_depth_range(by_w, 0.0f, 1.0f);
}

void set_clear_color(Drawer& drawer, const float (&color)[3]) {
    // Not cut to a byte: a color past 1 goes over into the one beside it, as in the original.
    const auto byte_of = [](float x) { return crt::to_u32(x * 255.0f); };
    drawer.m_clear_color = byte_of(color[0]) << 24 | byte_of(color[1]) << 16 | byte_of(color[2]) << 8 | 0xFF;
}

void clear_screen(Drawer& drawer) {
    const bool color = drawer.m_clears_color, depth = drawer.m_clears_depth;
    if (!color && !depth && drawer.m_clear_stencil == 0)
        return;
    DrawTarget& target = *g_draw_request.m_target_now;
    for (int i = 0; i < 4; ++i)
        target.m_clear_color[i] = static_cast<float>(drawer.m_clear_color >> (24 - 8 * i) & 0xFF) * 0x1.010102p-8f;   // @ 0x00152BB0
    target.m_clear_depth = drawer.m_clear_depth;
    target.m_clear_stencil = static_cast<uint8_t>(drawer.m_clear_stencil);
    if (!color && !depth)
        return;
    settle_target();   // @ 0x00153758
    if (!g_renderer)
        return;
    const float (&rgba)[4] = target.m_clear_color;
    // @ 0x0017A320. A depth is made whole first: whatever is below 1 is 0.
    g_renderer->clear({g_draw_request.m_screen == 2, color, depth, {rgba[0], rgba[1], rgba[2], rgba[3]}, crt::to_u32(target.m_clear_depth) == 0 ? 0.0f : 1.0f});
}

void set_flat(Drawer& drawer, bool on, bool always) {
    if (drawer.m_flat == on && !always)
        return;
    drawer.m_flat = on;
    Shader* none = nullptr;
    Shader*& current = g_shader_list ? g_shader_list->m_current : none;
    if (!on) {
        choose_shader(drawer, current, nullptr, g_told);
        set_texture_magnify(0, 0);
        set_texture_minify(0, 0);
        for (int unit = 0; unit < 3; ++unit)
            set_texture_on(unit, false);
        set_blend(false);
        set_alpha_test(false);
        set_cull(3);
        set_depth_test(true);
        set_depth_compare(5);
        set_depth_write(true);
        set_blend_equation(0);
        set_blend_factors(1, 0);
        set_color_writes(true);
        return;
    }
    drawer.m_look = -1;
    drop_kept_textures();
    drop_kept_state();
    static const StringId s_name("shader_hud");   // @ 0x0070AEB4
    choose_shader(drawer, current, g_shader_list ? g_shader_list->find(s_name) : nullptr, g_told);
    set_fog(false);
    set_texture_wrap_t(0, 0);
    set_texture_wrap_s(0, 0);
    set_texture_magnify(0, 2);
    set_texture_minify(0, 2);
    set_texture_on(1, false);
    set_texture_on(2, false);
    set_texture_on(0, true);
    set_blend(true);
    set_alpha_test(false);
    set_cull(3);
    set_depth_test(false);
    set_depth_compare(0);
    set_depth_write(false);
    set_color_writes(true);
    if (drawer.m_numbers.m_flat_info)
        set_row(*drawer.m_numbers.m_flat_info, {0, 0, 0, 0}, g_told);
    set_mix_color(1, 255, 0, 0, 0);
}

void draw_depth_alone(Drawer& drawer, bool on) {
    Shader* none = nullptr;
    choose_shader(drawer, g_shader_list ? g_shader_list->m_current : none, nullptr, g_told);
    if (!on) set_color_writes(true);
    set_cull(3);
    set_stencil(false);
    if (on) {
        set_color_writes(false);
        set_blend(false);
        set_depth_test(true);
        set_depth_write(true);
        set_alpha_test(false);
        set_stencil(false);
        set_depth_compare(4);
        for (int unit = 0; unit < 3; ++unit) set_texture(unit, nullptr);
        for (int unit = 0; unit < 3; ++unit) set_texture_on(unit, false);
        set_cull(3);
    } else {
        set_alpha_compare(0);
    }
    drawer.m_sets_materials = drawer.m_draws_nodes = true;
}

static void draw_over_wider_view(Drawer& drawer, ScreenPicture& picture) {
    add_viewport({0, 0, kTopLength + 2 * g_points_beside, 240});
    draw_screen_picture(drawer, picture);
    take_viewport();
}

static void draw_picture_beside(Drawer& drawer, ScreenPicture& picture) {
    const Beside beside = g_points_beside != 0 && g_draw_request.m_screen != 2 ? picture.m_beside : Beside::kNothing;
    if (beside == Beside::kItself) return draw_over_wider_view(drawer, picture);
    if (beside == Beside::kBlack) {
        uint8_t color[4];
        std::copy_n(picture.m_color, 4, color);
        std::fill_n(picture.m_color, 3, uint8_t(0));
        draw_over_wider_view(drawer, picture);
        std::copy_n(color, 4, picture.m_color);
    }
    draw_screen_picture(drawer, picture);
}

void draw_items(Drawer& drawer, DrawnItem* const* items, uint32_t count) {
    bool begun = false;
    for (uint32_t i = 0; i < count; ++i) {
        const DrawnItem& item = *items[i];
        if (item.m_part == 0 || (item.m_kind != kScreenPictureItem && item.m_kind != kSpriteItem && item.m_kind != kTextItem))
            continue;
        if (!begun) {
            begun = true;
            drawer.m_drawn_flags = 2;
            drop_kept_textures();
            drop_kept_state();
            set_flat(drawer, true, false);
        }
        if (item.m_kind == kScreenPictureItem)
            draw_picture_beside(drawer, *static_cast<ScreenPicture*>(item.m_holder->m_drawn));
        else if (item.m_kind == kSpriteItem)
            draw_sprite(drawer, *static_cast<FlatSprite*>(item.m_holder->m_drawn));
        else
            draw_text(drawer, *static_cast<FlatText*>(item.m_holder->m_drawn));
    }
}

void show_home_sign(Drawer& drawer) {
    if (drawer.m_shows_home_sign)
        return;
    drawer.m_shows_home_sign = true;
    drawer.m_home_sign_since = 0;
}

void draw_home_sign(Drawer& drawer) {
    if (!drawer.m_shows_home_sign)
        return;
    set_flat(drawer, true, true);
    ScreenPicture& picture = *drawer.m_home_sign;
    set_texture(0, picture.m_texture);
    set_blend_equation(0);
    set_blend_factors(6, 7);
    set_blend(true);
    const Matrix& matrix = settle(picture, drawer);
    if (drawer.m_numbers.m_flat_place)   // FIX (A): the original reads through null
        set_matrix(*drawer.m_numbers.m_flat_place, matrix.rows, g_told);
    if (drawer.m_home_sign_since == 0)
        drawer.m_home_sign_since = g_clock->ms_since_start();
    const uint32_t ms = g_clock->ms_since_start() - drawer.m_home_sign_since;
    uint32_t alpha;
    if (ms < 84) {
        alpha = crt::to_u32(static_cast<float>(ms) * 255.0f * 0x1.861862p-7f) & 0xFF;
    } else if (ms < 1084) {
        alpha = 255;
    } else if (ms <= 1417) {
        alpha = crt::to_u32((1.0f - (static_cast<float>(ms) - 1084.0f) * 0x1.899c1p-9f) * 255.0f) & 0xFF;
    } else {
        alpha = 0;
        drawer.m_shows_home_sign = false;
        drawer.m_home_sign_since = 0;
    }
    set_mix_color(0, 64, 64, 64, static_cast<uint8_t>(alpha >> 2));
    set_vertex_format(picture.m_vertices[picture.m_vertices_now]);
    set_index_buffer(picture.m_indices);
    draw_item(drawer, false);
    set_flat(drawer, false, true);
}

void end_view(Drawer& drawer) {
    take_viewport();
    drawer.m_draws = 0;
}

void reset_drawing(Drawer& drawer) {
    drawer.m_drawn_flags = 0xF;
    drawer.m_object_place = nullptr;
    drawer.m_pixel_lights = drawer.m_corner_lights = drawer.m_found_pixel_lights = drawer.m_found_corner_lights = 0;
    drawer.m_camera = nullptr;
    drawer.m_material = nullptr;
    restart_settings();
    set_flat(drawer, false, true);
    drawer.m_eye = -1;
}

}  // namespace msr::game
