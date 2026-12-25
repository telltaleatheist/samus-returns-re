// Which vertex program draws, and the numbers it is given as soon as it is chosen.
#pragma once
#include <cstdint>

#include "game/graphics/drawer.h"
#include "game/graphics/shader_list.h"

namespace msr::game {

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
