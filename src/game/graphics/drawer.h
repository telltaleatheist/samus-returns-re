// The object that draws: the camera, the view, the program in use and what a frame starts with. docs/graphics.md.
#pragma once
#include <cstdint>

#include "game/graphics/color_mixing.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

struct ProgramNumber;
struct Texture;
struct ScreenPicture;
struct Shader;
struct VertexProgram;

// The numbers of a program that the game gives values, found by id. Null: the program has no such number.
struct DrawerNumbers {
    static constexpr uint32_t k3dsSize = 0xA0;

    const ProgramNumber* m_projection;           // +0x00
    const ProgramNumber* m_view;                 // +0x04
    const ProgramNumber* m_world;                // +0x08
    const ProgramNumber* m_texture_places;       // +0x0C
    const ProgramNumber* m_texture_moves[2];     // +0x10
    const ProgramNumber* m_flat_place;           // +0x18
    const ProgramNumber* m_flat_info;            // +0x1C
    // +0x20 not kept, 4 bytes: nothing sets it
    const ProgramNumber* m_light_colors[6];      // +0x24
    const ProgramNumber* m_light_places[6];      // +0x3C
    const ProgramNumber* m_joints;               // +0x54
    const ProgramNumber* m_joint_use;            // +0x58
    const ProgramNumber* m_depth_color;          // +0x5C
    const ProgramNumber* m_light_strength;       // +0x60
    const ProgramNumber* m_light_strength_too;   // +0x64, by the same id
    const ProgramNumber* m_sky;                  // +0x68
    const ProgramNumber* m_ground;               // +0x6C
    const ProgramNumber* m_with_joints[3];       // +0x70, switches from here on: none, one or several to a corner
    const ProgramNumber* m_with_normals;         // +0x7C
    const ProgramNumber* m_with_lights;          // +0x80
    const ProgramNumber* m_with_sky;             // +0x84
    const ProgramNumber* m_with_depth_color;     // +0x88
    const ProgramNumber* m_with_texture_moves[2];   // +0x8C
    const ProgramNumber* m_with_depth_offset;    // +0x94
    const ProgramNumber* m_lit_by_corner;        // +0x98
    const ProgramNumber* m_light_count;          // +0x9C, a loop
};

// What a camera keeps for drawing. Its matrices and the space it sees aren't ported.
struct CameraView {
    float m_scale;   // +0x58, what it is wasn't identified
};

// @ 0x0013F254, whose values these are.
struct Drawer {
    void tell_frame() const;                     // @ 0x0013F084, the settings every frame starts with

    const CameraView* m_camera = nullptr;        // +0x04
    float m_speed = 1.0f;                        // +0x08, the scene's: 0 while it is paused
    uint32_t m_clear_color = 0;                  // +0x0C, a byte each from the top down: red, green, blue, alpha
    float m_clear_depth = 1.0f;                  // +0x10
    int32_t m_clear_stencil = 0;                 // +0x14
    // +0x44 not kept, 35216 bytes: the items of a pass and lists of them; ours draws them as they come
    // +0x89E0 not kept, 4 bytes: which of them are being drawn
    // +0x89E4 not kept, 1 byte: another way of drawing meshes
    // +0x8B30 not kept, 4 bytes: only 0x0058D160 uses it here
    float m8B70 = 1.0f;                          // +0x8B70
    ScreenPicture* m_home_sign = nullptr;        // +0x8B00, that HOME isn't allowed
    float m_view_x = 0.0f;                       // +0x8ADC, the part of the screen that is drawn in
    float m_view_y = 0.0f;                       // +0x8AE0
    float m_view_width = 1.0f;                   // +0x8AE4
    float m_view_height = 1.0f;                  // +0x8AE8
    float m_view_nearest = 0.0f;                 // +0x8AEC
    float m_view_farthest = 1.0f;                // +0x8AF0
    float m_fourth = 0.0f;                       // +0x8B94, what stands last in two of the rows
    // +0x8BB0 not kept, 12 bytes: for meshes
    // +0x8BFC not kept, 4 bytes: for meshes
    // +0x8C30 not kept, 4 bytes: for meshes
    float m_fog_color[3] = {};                   // +0x8C34
    float m_fog_start = 0.0f;                    // +0x8C44, both as fractions
    float m_fog_end = 0.0f;                      // +0x8C48
    float m8C54 = 1.0f;                          // +0x8C54
    float m_light[3] = {};                       // +0x8C58, what falls on everything alike
    // +0x8C6C not kept, 4 bytes: the material that the last mesh had
    float m_view[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};         // +0x8CF8
    float m_projection[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};   // +0x8D78
    int32_t m_eye = -1;                          // +0x8EF8, -1: not one of the two
    uint32_t m_draws = 0;                        // +0x8EFC, in this pass
    DrawerNumbers m_numbers = {};                // +0x8F08, the current program's
    VertexProgram* m_program = nullptr;          // +0x9014
    Shader* m_shader = nullptr;                  // +0x9018
    resource::Resource* m_home_sign_file = nullptr;      // +0x901C
    const Texture* m_home_sign_texture = nullptr;        // +0x9020
    uint32_t m_home_sign_since = 0;              // +0x9024, in the clock's milliseconds; 0: not begun
    DrawerNumbers m_found[100] = {};             // +0x9028, each shader's, kept from when it was first chosen
    uint32_t m_found_count = 0;                  // +0xCEA8
    int32_t m_look = -1;                         // +0xCEAC, the last picture's or text's; -1: there was none yet
    bool m_clears_color = true;                  // +0xCEB3
    bool m_clears_depth = true;                  // +0xCEB4
    bool m_flat = false;                         // +0xCEB7, set up for pictures and text
    // +0xCEB8 not kept, 1 byte: only 0x0058D160 uses it here
    bool m_fog = false;                          // +0xCEBE
    bool m_shows_home_sign = false;              // +0xCEC2
    float m_light_strength = 0.0f;               // +0xCEC4
    float m_light_strength_row[4] = {1, 1, 1, 0};   // +0xCEC8
    float m_texture_places[4] = {};              // +0xCED8
    float m_offsets[2][2] = {};                  // +0xCEE8
    float m_scales[2][2] = {{1, 1}, {1, 1}};     // +0xCEF8
    float m_angles[2] = {};                      // +0xCF08
    uint8_t m_joint_use = 0;                     // +0xCF10, which of m_with_joints
    Rgba m_fourth_color = {0, 0, 0, 255};        // +0xCF11, for the constant colors of these numbers
    Rgba m_fifth_color = {0, 0, 0, 255};         // +0xCF15
    Rgba m_third_color = {0, 0, 0, 0};           // +0xCF19
};
extern Drawer* g_drawer;                         // @ 0x0076F348

struct DrawDefaults {
    bool m_clears_pictures = true;               // +0x00, once, at the first frame
    bool m_off = false;                          // +0x01, no pass draws anything
    // +0x02 not kept, 1 byte: the loading screen's thread runs (0x0015660C)
    bool m_depth_offset = true;                  // +0x05
    float m_brightness = 1.0f;                   // +0x08, of the light on everything
    float m_light_scale = 0x1.4c447cp-7f;        // +0x1C
    // +0x38 not kept, 4 bytes: how many meshes had the material of the one before
};
extern DrawDefaults g_draw_defaults;             // @ 0x0070AE50

}  // namespace msr::game
