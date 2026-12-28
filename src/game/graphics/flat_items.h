// The three things a flat pass draws: a picture over a whole screen, a sprite, and a run of text. docs/graphics.md, "Pictures and text".
#pragma once
#include <cstdint>

#include "game/graphics/drawer.h"
#include "game/graphics/texture_pool.h"
#include "game/graphics/vertex_format.h"
#include "game/graphics/vertex_numbers.h"
#include "game/math/matrix.h"

namespace msr::game {

enum class ShownTo : int32_t { kLeftEye = 0, kRightEye = 1, kBothEyes = 2 };

// What a picture over the whole upper screen does to the wider view's two sides (beside_view.h).
enum class Beside : uint8_t { kNothing, kItself, kBlack };

// What the fades cover a screen with.
struct ScreenPicture {
    static constexpr uint32_t k3dsSize = 0x13C;
    // +0x00 not kept, 20 bytes: its class and its place in a pool
    Matrix m_place;                  // +0x14
    const Texture* m_texture;        // +0x54
    VertexFormat* m_vertices[2];     // +0x58
    uint32_t m_vertices_now;         // +0x60, which of the two
    IndexBuffer* m_indices;          // +0x64
    // +0x68 not kept, 64 bytes: a matrix that nothing ported reads
    float m_on_texture[4][2];        // +0xA8, where each corner lies on the texture
    int32_t m_blend_equation;        // +0xC8
    int32_t m_blend_source;          // +0xCC
    int32_t m_blend_target;          // +0xD0
    // +0xD4 not kept, 4 bytes: a yes or no that nothing ported reads
    float m_color_given[4];          // +0xD8, m_color before it was rounded
    Matrix m_on_screen;              // +0xE8, m_place for the screen's shape, once m_settled
    ShownTo m_shown_to;              // +0x128, with m_per_eye
    int32_t m_look;                  // +0x12C, one number for the blending and the filter: the same one, the same settings
    int32_t m130;                    // +0x130, 1: the second constant color is 0 while it is drawn
    uint8_t m_color[4];              // +0x134
    bool m_hidden;                   // +0x138, until its vertices are filled
    bool m_smooth;                   // +0x139
    bool m_settled;                  // +0x13A
    bool m_per_eye;                  // +0x13B, in 3D there is one for each eye; without it, the one for both
    Beside m_beside = Beside::kNothing;   // ours alone: what it does to the wider view's sides
};

// One picture of the menus, cut from a sheet.
struct FlatSprite {
    Vector3 m_place;                 // +0x24
    Vector3 m_scale;                 // +0x30
    VertexFormat* m_vertices[2];     // +0x7C
    uint32_t m_vertices_now;         // +0x84
    IndexBuffer* m_indices;          // +0x88
    const Texture* m_texture;        // +0x8C
    int32_t m_blend_equation;        // +0x98
    int32_t m_blend_source;          // +0x9C
    int32_t m_blend_target;          // +0xA0
    Matrix m_on_screen;              // +0xB8
    int32_t m_look;                  // +0xF8
    bool m_settled;                  // +0xFC
    bool m_smooth;                   // +0xFE
    uint8_t m_color[4];              // +0x100
};

// What is drawn lies half a point of the top screen, 400 by 240, to the left and up.
constexpr float half_a_point_left(float x) { return x - 0.5f / (400.0f * 2.0f); }   // @ 0x001910B8
constexpr float half_a_point_up(float y) { return 0.5f / (240.0f * 2.0f) + y; }     // @ 0x0019107C

struct FlatText {
    Vector3 m_place;                 // +0x24
    Vector3 m_scale;                 // +0x30
    VertexFormat* m_vertices[2];     // +0xC8
    uint32_t m_vertices_now;         // +0xD0
    IndexBuffer* m_indices;          // +0xD4
    const Texture* m_texture;        // +0xD8
    int32_t m_blend_equation;        // +0xDC
    int32_t m_blend_source;          // +0xE0
    int32_t m_blend_target;          // +0xE4
    Matrix m_on_screen;              // +0x100
    int32_t m_look;                  // +0x140
    bool m_settled;                  // +0x144
    bool m_smooth;                   // +0x147
    uint8_t m_color[4];              // +0x148
};

void draw_screen_picture(Drawer& drawer, ScreenPicture& picture);   // @ 0x0058BFA0
void draw_sprite(Drawer& drawer, FlatSprite& sprite);   // @ 0x0058B3E0
void draw_text(Drawer& drawer, FlatText& text);         // @ 0x0058B7D0

const Matrix& settle(ScreenPicture& picture, const Drawer& drawer);   // @ 0x005DF478
const Matrix& settle(FlatSprite& sprite, const Drawer& drawer);   // @ 0x005DF4D8
const Matrix& settle(FlatText& text, const Drawer& drawer);       // @ 0x005DF5A0

// Tells what changed, unless that is done, and draws.
void draw_item(Drawer& drawer, bool told);              // @ 0x005899DC

}  // namespace msr::game
