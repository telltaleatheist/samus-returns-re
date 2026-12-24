// Which vertex program draws, and the numbers it is given as soon as it is chosen.
#pragma once
#include <cstdint>

#include "game/graphics/shader_list.h"

namespace msr::game {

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

void find_numbers(const Shader& shader, DrawerNumbers* out);   // @ 0x001BDCCC

// How a material moves one of its textures: scaled, turned about its middle, shifted.
struct TextureMove {
    float m_scale[2];    // +0x08
    float m_angle;       // +0x10
    float m_offset[2];   // +0x14
};

void texture_move_rows(float angle, float (&rows)[2][4], const float (&offset)[2], const float (&scale)[2]);   // @ 0x001B46B4

struct DrawMaterial {
    const TextureMove* m_texture_moves[2];   // +0x4C
    float m_texture_places[3];               // +0x58
};

struct DrawCamera {
    float m_scale;   // +0x58, what it is wasn't identified
};

// The part of the drawing object that programs reach.
struct Drawer {
    const DrawCamera* m_camera;          // +0x04
    float m_fourth;                      // +0x8B94, what stands last in two of the rows
    float m_view[4][4];                  // +0x8CF8
    float m_projection[4][4];            // +0x8D78
    DrawerNumbers m_numbers;             // +0x8F08, the current program's
    VertexProgram* m_program;            // +0x9014
    Shader* m_shader;                    // +0x9018
    DrawerNumbers m_found[100];          // +0x9028, each shader's, kept from when it was first chosen
    uint32_t m_found_count;              // +0xCEA8
    float m_light_strength;              // +0xCEC4
    float m_light_strength_row[4];       // +0xCEC8
    float m_texture_places[4];           // +0xCED8
    float m_offsets[2][2];               // +0xCEE8
    float m_scales[2][2];                // +0xCEF8
    float m_angles[2];                   // +0xCF08
    uint8_t m_joint_use;                 // +0xCF10, which of m_with_joints
};

struct DrawDefaults {
    bool m_depth_offset;    // +0x05
    float m_light_scale;    // +0x1C
};
extern DrawDefaults g_draw_defaults;   // @ 0x0070AE50

// @ 0x0019391C. Null: none. It leaves no vertex format and no index buffer chosen.
void set_program(const VertexProgram* program, gfx::DrawSettings& told);

// @ 0x001750BC. True when the program changes; then it gets its first numbers. `current` is what the list of shaders keeps.
bool choose_shader(Drawer& drawer, Shader*& current, Shader* shader, gfx::DrawSettings& told);

// `always`: tell even what hasn't changed. Null for a material: back to where a program starts.
void set_light_strength(Drawer& drawer, float strength, bool always, gfx::DrawSettings& told);        // @ 0x0019A560
void set_texture_places(Drawer& drawer, const DrawMaterial* material, gfx::DrawSettings& told);       // @ 0x0019AC0C
void set_texture_moves(Drawer& drawer, const DrawMaterial* material, gfx::DrawSettings& told);        // @ 0x0019A7A8
void set_joint_use(Drawer& drawer, uint8_t use, bool always, gfx::DrawSettings& told);                // @ 0x0019A6FC

}  // namespace msr::game
