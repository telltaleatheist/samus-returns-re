// The object that draws: the camera, the view, the program in use and what a frame starts with. docs/graphics.md.
#pragma once
#include <cstdint>

#include "game/graphics/color_mixing.h"
#include "game/graphics/scene_objects.h"
#include "game/math/matrix.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

struct Material;
struct ProgramNumber;
struct SceneLight;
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

// A light of the scene that has some strength.
struct ChosenLight {
    static constexpr uint32_t k3dsSize = 8;

    const SceneLight* m_light;                   // +0x00
    float m_strength;                            // +0x04
};

// @ 0x0013F254, whose values these are.
struct Drawer {
    void tell_frame() const;                     // @ 0x0013F084, the settings every frame starts with
    void reset_picture_colors();                 // @ 0x00175484
    bool set_picture_color(uint32_t which, const float (&color)[4]);   // @ 0x001D5994, false: there are only two
    bool set_picture_strength(uint32_t which, float strength);         // @ 0x0019A628
    void set_overall_light(const float (&color)[4]);   // @ 0x00175454
    void set_depth_color(const float (&color)[4]);     // @ 0x00155D0C, the constant color 3

    const CameraView* m_camera = nullptr;        // +0x04
    float m_speed = 1.0f;                        // +0x08, the scene's: 0 while it is paused
    uint32_t m_clear_color = 0;                  // +0x0C, a byte each from the top down: red, green, blue, alpha
    float m_clear_depth = 1.0f;                  // +0x10
    int32_t m_clear_stencil = 0;                 // +0x14
    // +0x44 not kept, 35228 bytes: the items of a pass, lists of them and how their keys are made; a model's are in WorldEntries (world_entries.h), a flat pass draws them as they come
    uint32_t m_drawn_flags = 0xF;                // +0x89E0, only materials with one of these are drawn: 1 solid, the others not
    // +0x89E4 not kept, 1 byte: the way of drawing (0x00589BA8), of eight; with any but 0 no light is chosen (docs/graphics.md, "The lights")
    // +0x8B30 not kept, 4 bytes: only 0x0058D160 uses it here
    // The picture's two colors: a strength, then red, green, blue and alpha. docs/graphics.md, "The picture's colors".
    float m_picture_colors[2][5] = {{1, 0, 0, 0, 1}, {1, 0, 0, 0, 1}};   // +0x8B60
    ScreenPicture* m_home_sign = nullptr;        // +0x8B00, that HOME isn't allowed
    float m_view_x = 0.0f;                       // +0x8ADC, the part of the screen that is drawn in
    float m_view_y = 0.0f;                       // +0x8AE0
    float m_view_width = 1.0f;                   // +0x8AE4
    float m_view_height = 1.0f;                  // +0x8AE8
    float m_view_nearest = 0.0f;                 // +0x8AEC
    float m_view_farthest = 1.0f;                // +0x8AF0
    // +0x8AF4 not kept, 12 bytes: what an effect lays over all, the one in use and one for each eye (PictureEffects has ours)
    float m_depth_color[4] = {};                 // +0x8B88, m_third_color as it was set; the last also stands in two of the rows
    Vector3 m_sky{0, 0, 0};                      // +0x8B98, for light at the corners
    Vector3 m_ground{0, 0, 0};                   // +0x8BA4
    const Matrix* m_object_place = nullptr;      // +0x8BB0, for the next meshes
    uint32_t m_pixel_lights = 0;                 // +0x8BB4, how many lights fall on pixels
    uint32_t m_corner_lights = 0;                // +0x8BB8, how many fall on corners, in the vertex program
    uint32_t m_most_pixel_lights = 7;            // +0x8BBC
    uint32_t m_most_corner_lights = 6;           // +0x8BC0
    ChosenLight m_for_pixels[7] = {};            // +0x8BC4, the first ones of the pass's with any strength
    uint32_t m_found_pixel_lights = 0;           // +0x8BFC
    ChosenLight m_for_corners[6] = {};           // +0x8C00
    uint32_t m_found_corner_lights = 0;          // +0x8C30
    float m_fog_color[3] = {};                   // +0x8C34
    // +0x8C40 not kept, 4 bytes: the fog color's fourth
    float m_fog_start = 0.0f;                    // +0x8C44, both as fractions
    float m_fog_end = 0.0f;                      // +0x8C48
    float m8C54 = 1.0f;                          // +0x8C54
    float m_light[4] = {};                       // +0x8C58, what falls on everything alike; the last isn't used
    // +0x8C68 not kept, 4 bytes: the node of the last thing that is drawn many times over (0x0058A4BC, not ported)
    const Material* m_material = nullptr;        // +0x8C6C, the last mesh's
    // +0x8C70 not kept, 128 bytes: the same two before they are made for each eye
    float m_view[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};         // +0x8CF8
    // +0x8D38 not kept, 64 bytes: the right eye's
    float m_projection[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};   // +0x8D78
    // +0x8DB8 not kept, 64 bytes: the right eye's
    int32_t m_eye = -1;                          // +0x8EF8, -1: not one of the two
    uint32_t m_draws = 0;                        // +0x8EFC, in this pass
    DrawerNumbers m_numbers = {};                // +0x8F08, the current program's
    Vector3 m_shift{0, 0, 0};                    // +0x8FFC, of every mesh
    float m_slanted_view = 1.0f;                 // +0x9008, how far cameras still see that don't look along z, in 2000s; 0: all alike
    resource::Resource* m_mask_file = nullptr;           // +0x900C
    const Texture* m_mask = nullptr;             // +0x9010, for the Phase Drift's effect (picture_effects.h)
    VertexProgram* m_program = nullptr;          // +0x9014
    Shader* m_shader = nullptr;                  // +0x9018
    resource::Resource* m_home_sign_file = nullptr;      // +0x901C
    const Texture* m_home_sign_texture = nullptr;        // +0x9020
    uint32_t m_home_sign_since = 0;              // +0x9024, in the clock's milliseconds; 0: not begun
    DrawerNumbers m_found[100] = {};             // +0x9028, each shader's, kept from when it was first chosen
    uint32_t m_found_count = 0;                  // +0xCEA8
    int32_t m_look = -1;                         // +0xCEAC, the last picture's or text's; -1: there was none yet
    bool m_in_cutscene = false;                  // +0xCEB0, a cutscene plays or is made ready (0x001B972C)
    bool m_clears_color = true;                  // +0xCEB3
    bool m_clears_depth = true;                  // +0xCEB4
    // +0xCEB6 not kept, 1 byte: on, the world stands before a dark blue, whatever color it has
    bool m_flat = false;                         // +0xCEB7, set up for pictures and text
    // +0xCEB8 not kept, 1 byte: only 0x0058D160 uses it here
    bool m_draws_nodes = true;                   // +0xCEBA, off: none of a model
    bool m_drew_node = false;                    // +0xCEBB
    bool m_sets_materials = true;                // +0xCEBC, off: the settings stay as they are
    bool m_about_camera = false;                 // +0xCEBD (0x0019B330), the camera is made to stand at 0, 0 and the meshes are shifted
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
    float m_sky_share = 1.0f;                    // +0x0C, of light at the corners; how each is used is up to the program
    float m_ground_share = 1.0f;                 // +0x10
    float m_corner_lights = 1.0f;                // +0x18, times the color of each
    float m_light_scale = 0x1.4c447cp-7f;        // +0x1C
    uint32_t m_same_materials = 0;               // +0x38, how many meshes had the material of the one before
    int32_t m_short_run = 5;                     // +0x48, fewer things apart than this are sorted another way (WorldEntries::sort)
};
extern DrawDefaults g_draw_defaults;             // @ 0x0070AE50

}  // namespace msr::game
