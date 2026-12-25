#include "game/graphics/screen_picture.h"

#include <cstring>

#include "crt/arm_float.h"
#include "game/math/unit.h"

namespace msr::game {

namespace {

constexpr Matrix kNoChange = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};

constexpr float kLeft = half_a_point_left(-1), kRight = half_a_point_left(1), kTop = half_a_point_up(1), kBottom = half_a_point_up(-1);
constexpr float kCorners[4][2] = {{kLeft, kBottom}, {kLeft, kTop}, {kRight, kTop}, {kRight, kBottom}};   // @ 0x00764E58
constexpr float kOnTexture[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}};   // @ 0x00764F04
constexpr uint16_t kIndices[6] = {0, 2, 1, 0, 3, 2};                    // @ 0x00764E78

constexpr uint32_t floats(uint32_t count) { return count << 16 | 3; }

}  // namespace

ScreenPicture* make_picture(const Texture* texture) {
    auto* const picture = new ScreenPicture{};
    picture->m_place = picture->m_on_screen = kNoChange;
    picture->m_texture = texture;
    std::memcpy(picture->m_on_texture, kOnTexture, sizeof kOnTexture);
    picture->m_blend_source = 6;
    picture->m_blend_target = 7;
    for (float& part : picture->m_color_given)
        part = 0.25f;
    for (uint8_t& part : picture->m_color)
        part = 64;
    picture->m_look = 3;
    picture->m_hidden = true;
    picture->m_indices = make_indices(sizeof kIndices, nullptr, kOwnsData);
    set_indices(picture->m_indices, 6, 1 << 16 | 2, kIndices);
    for (VertexFormat*& vertices : picture->m_vertices)
        vertices = make_vertices(0x80, nullptr, kNotKept | kOwnsData);
    return picture;
}

void free_picture(ScreenPicture* picture) {
    if (!picture)
        return;
    for (VertexFormat* vertices : picture->m_vertices)
        free_vertices(vertices);
    free_indices(picture->m_indices);
    delete picture;
}

void place_picture(ScreenPicture* picture, const Matrix& place) {
    picture->m_settled = false;
    picture->m_place = place;
}

void color_picture(ScreenPicture* picture, const float (&color)[4]) {
    for (int i = 0; i < 4; ++i) {
        picture->m_color_given[i] = color[i];
        picture->m_color[i] = static_cast<uint8_t>(crt::to_u32(color[i] * 255.0f));
    }
}

void color_picture_within(ScreenPicture* picture, const float (&color)[4]) {
    color_picture(picture, {unit(color[0]), unit(color[1]), unit(color[2]), unit(color[3])});
}

void set_picture_corner(ScreenPicture* picture, int which, const float (&on_texture)[2]) {
    constexpr int kKept[4] = {1, 2, 0, 3};
    if (which >= 0 && which < 4) {
        picture->m_on_texture[kKept[which]][0] = on_texture[0];
        picture->m_on_texture[kKept[which]][1] = on_texture[1];
    }
    picture->m_hidden = true;
}

namespace {

// @ 0x005546A4
void choose_look(ScreenPicture& picture) {
    const bool adds = picture.m_blend_target == 1;
    picture.m_look = picture.m_smooth ? (adds ? 0 : 1) : (adds ? 2 : 3);
}

}  // namespace

void set_picture_blending(ScreenPicture* picture, int32_t equation, int32_t source, int32_t target) {
    picture->m_blend_equation = equation;
    picture->m_blend_source = source;
    picture->m_blend_target = target;
    choose_look(*picture);
}

void set_picture_smooth(ScreenPicture* picture, bool smooth) {
    picture->m_smooth = smooth;
    choose_look(*picture);
}

void set_second_color(ScreenPicture* picture, int32_t given) {
    if (picture->m130 == given) return;
    picture->m130 = given;
    picture->m_hidden = true;
}

void fill_picture(ScreenPicture* picture) {
    if (!picture || !picture->m_hidden)
        return;
    picture->m_vertices_now = 1 - picture->m_vertices_now;
    VertexFormat* const vertices = picture->m_vertices[picture->m_vertices_now];
    float colors[4][4];                                          // @ 0x00764E84, 0x00764EC4
    for (auto& corner : colors)
        for (float& part : corner)
            part = picture->m130 == 1 ? 1.0f : 0.25f;
    set_attribute(vertices, kPlace, 0, floats(2), kCorners, sizeof kCorners);
    set_attribute(vertices, kTexture0, 0x20, floats(2), picture->m_on_texture, sizeof kOnTexture);
    set_attribute(vertices, kColor, 0x40, floats(4), colors, sizeof colors);
    settle_vertices(vertices);
    picture->m_hidden = false;
}

}  // namespace msr::game
