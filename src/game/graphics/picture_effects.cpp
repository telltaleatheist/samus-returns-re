#include "game/graphics/picture_effects.h"

#include "crt/arm_float.h"
#include "game/graphics/beside_view.h"
#include "game/graphics/color_mixing.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_items.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/program_choice.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_units.h"

namespace msr::game {

PictureEffects g_picture_effects;
bool g_bloom_wanted = true;

namespace {

using crt::canonical;

constexpr uint16_t kWidth = 256, kHeight = 512;   // of the copy: a texture's sizes, with room for the picture as it lies
constexpr int kHalves = 3;

// The copies: the whole picture, then each half as large as the one before (0x005E1000). The addresses only name them to the renderer.
constexpr uint8_t kNames[kHalves + 1] = {};
constexpr Texture copy_of(int halves) {
    return {.m_format = 0, .m_width = uint16_t(kWidth >> halves), .m_height = uint16_t(kHeight >> halves), .m_sizes = 1, .m_texels = &kNames[halves], .m_place = 0};
}
constexpr Texture kCopies[kHalves + 1] = {copy_of(0), copy_of(1), copy_of(2), copy_of(3)};

// @ 0x0058FD90
bool copy_smaller_and_smaller() {
    if (!g_renderer) return false;
    for (int i = 0; i <= kHalves; ++i)
        if (!g_renderer->copy_picture({i == 0 ? nullptr : kCopies[i - 1].m_texels, kCopies[i].m_texels, kCopies[i].m_width, kCopies[i].m_height})) return false;
    return true;
}

// The shape's corners on the copy, of which the picture is only a part. @ 0x001562FC
void fit_to_copy(ScreenPicture* shape, float length) {
    const float right = canonical(240.0f / kWidth), top = canonical(length / kHeight);
    const float corners[4][2] = {{0, 0}, {right, 0}, {0, top}, {right, top}};
    for (int i = 0; i < 4; ++i) set_picture_corner(shape, i, corners[i]);
    fill_picture(shape);
}

// Settings for one picture over all. @ 0x0058B0B4
void begin_effect(Drawer& drawer, Shader* shader, const ScreenPicture& shape) {
    drawer.m_look = -1;
    set_flat(drawer, true, true);
    choose_shader(drawer, g_shader_list->m_current, shader, g_told);
    set_depth_test(false);
    set_depth_compare(0);
    set_blend(false);
    set_texture_on(0, true);
    set_vertex_format(shape.m_vertices[shape.m_vertices_now]);
    set_index_buffer(shape.m_indices);
    set_texture_magnify(0, 1);
    set_texture_minify(0, 1);
    if (drawer.m_numbers.m_flat_info) set_row(*drawer.m_numbers.m_flat_info, {0, 0, 0, 0}, g_told);
}

// These programs lay a picture down the other way than the flat ones: a quarter turn more. @ 0x0058C618
void place_over_all(Drawer& drawer) {
    if (!drawer.m_numbers.m_flat_place) return;
    constexpr float kShape = 1.6666666f, kSize = 0.6f;   // @ 0x001B2650, 0x0076CE20
    const Matrix turned = product(scale_matrix(canonical(kShape * kSize), kSize, 1), turn_by({0, 0, -0x1.921fb6p+0f}));
    Matrix place = product(scale_matrix(1, kShape, 1), turned);
    place.rows[1][3] = -place.rows[1][3];
    set_matrix(*drawer.m_numbers.m_flat_place, place.rows, g_told);
}

void set_effect_color(int which, const float (&color)[4]) {
    uint8_t bytes[4];
    for (int i = 0; i < 4; ++i) bytes[i] = uint8_t(crt::to_u32(color[i] * 255.0f));   // past 1 it begins again at 0, as in the original
    set_mix_color(which, bytes[0], bytes[1], bytes[2], bytes[3]);
}

template <int N>
void set_named(const Shader& shader, const char* name, const float (&rows)[N][4]) {
    if (const ProgramNumber* const number = number_named(shader, name)) set_rows(*number, N, rows, g_told);
}

}  // namespace

void PictureEffects::start() {
    mixer_ = g_shader_list->ask("pp_mixer");
    shape_ = make_picture(nullptr);
}

void PictureEffects::end() {
    if (mixer_) g_shader_list->give_back(mixer_);
    free_picture(shape_);
    mixer_ = nullptr;
    shape_ = nullptr;
}

bool PictureEffects::draw_bloom(Drawer& drawer, const Vector3& color, const Vector3& factor) {
    if (g_draw_request.m_screen == 2) return false;   // no world is drawn on the touch screen, and the copies are the top one's
    if (!g_bloom_wanted || !mixer_ || !program_of(*mixer_) || !copy_smaller_and_smaller()) return false;
    const float length = static_cast<float>(kTopLength + 2 * g_points_beside);
    fit_to_copy(shape_, length);
    begin_effect(drawer, mixer_, *shape_);
    for (int unit = 0; unit < 3; ++unit) {
        set_texture_border(unit, 0);
        set_texture_wrap_t(unit, 1);
        set_texture_wrap_s(unit, 1);
    }
    float moved[2][4];
    texture_move_rows(0, moved, {0, 0}, {1, 1});
    set_named(*mixer_, "uTex0Matrix", {{1, 0, 0, 0}, {0, 1, 0, 0}});
    set_named(*mixer_, "uTex1Matrix", moved);
    set_named(*mixer_, "uTex0Pivot", {{0, 0, 0, 0}});
    set_named(*mixer_, "uTex1Pivot", {{0, 0, 0, 0}});

    constexpr float kStrength = 3.0f * 1.5f;   // @ 0x00765F74
    const auto dimmed = [](float x) { return canonical(canonical(x * kStrength) * 0.5f); };
    set_effect_color(0, {1, 1, 1, 1});
    set_effect_color(1, {dimmed(color.x), dimmed(color.y), dimmed(color.z), dimmed(1)});
    set_effect_color(2, {factor.x, factor.y, factor.z, 1});
    set_effect_color(3, {0.33f, 0, 0, 1});
    place_over_all(drawer);
    set_texture_magnify(0, 0);   // @ 0x00170840
    set_texture_minify(0, 2);
    set_texture_magnify(1, 2);
    set_texture_minify(1, 2);
    set_blend(false);
    add_viewport({0, 0, static_cast<int32_t>(length), 240});
    set_texture(0, &kCopies[0]);
    set_texture_on(0, true);
    set_texture(1, &kCopies[kHalves]);
    set_texture_on(1, true);
    set_texture(2, nullptr);
    set_texture_on(2, false);
    if (tell_changes()) draw(false);
    take_viewport();
    return true;
}

}  // namespace msr::game
