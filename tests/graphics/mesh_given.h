// A material, a mesh and a model's object as the 3DS has them. Ours hold lists and more, which the harness can't lay out, so the
// tests give these, and mesh_stand_ins.cpp and material_stand_in.cpp make ours from them.
#pragma once
#include <cstdint>

#include "game/graphics/drawer.h"
#include "game/graphics/texture_units.h"
#include "game/graphics/vertex_format.h"

namespace msr {

struct FromGiven {
    float light38[2][4];             // +0x38
    float mix[3][4];                 // +0x58
};

struct TextureGiven {
    const game::Texture* m_texture;  // +0x00
    float m_scale[2];                // +0x08
    float m_angle;                   // +0x10
    float m_offset[2];               // +0x14
    uint32_t m_wrap_t;               // +0x1C
    uint32_t m_wrap_s;               // +0x20
};

struct ThreeNumbers {
    uint32_t m_numbers[3];           // +0x00
};

struct MaterialGiven {
    const FromGiven* m_from;         // +0x00
    game::Shader* m_shader;          // +0x04
    uint32_t m_cull;                 // +0x0C
    const float* m_light38[2];       // +0x1C
    const float* m_mix[3];           // +0x24
    uint8_t m_bytes[27];             // +0x30
    const TextureGiven* m_textures[3];   // +0x4C
    float m_texture_places[3];       // +0x58
    uint32_t m_alpha_compare;        // +0x68
    uint32_t m_depth_compare;        // +0x6C
    float m_light_strength;          // +0x70
    uint32_t m_flags;                // +0x74
    uint32_t m_blend;                // +0x78
    const ThreeNumbers* m_blending;  // +0x7C
    uint32_t m_stencil[6];           // +0x88
    uint32_t m_kept_state;           // +0xAC, how long the commands are; 0: none yet
    uint32_t m_kept_textures;        // +0xB4
    uint8_t m_switches[7];           // +0xB8
};

struct MeshIdGiven {
    bool m_shown;                    // +0x04
};

struct RowsGiven {
    float rows[3][4];                // +0x00
};

struct PartGiven {
    static constexpr uint32_t k3dsSize = 0x14;
    const RowsGiven* m_rows;         // +0x00
    game::IndexBuffer* m_indices;    // +0x04
    uint32_t m_count;                // +0x08
    uint8_t m_joints_each;           // +0x10
};

struct MeshGiven {
    game::VertexFormat* m_vertices;  // +0x00
    uint32_t m_count;                // +0x08
    const PartGiven* m_parts;        // +0x0C
};

struct NodeGiven {
    static constexpr uint32_t k3dsSize = 0x14;
    const MeshGiven* m_mesh;         // +0x00
    MaterialGiven* m_material;       // +0x04
    const MeshIdGiven* m_id;         // +0x08
    uint8_t m10;                     // +0x10
    uint8_t m11;                     // +0x11
};

struct ObjectGiven {
    uint32_t m_count;                // +0x28
    const NodeGiven* m_nodes;        // +0x2C
    Matrix m_place;                  // +0x40
};

struct ItemGiven {
    const ObjectGiven* m_object;     // +0x04
    const NodeGiven* m_node;         // +0x0C
};

struct CoveredGiven {
    static constexpr uint32_t k3dsSize = 0x08;
    const ObjectGiven* m_object;     // +0x00
};
struct CoverGiven {
    MaterialGiven* m_material;       // +0x04
    const CoveredGiven* m_covered;   // +0x08
    uint32_t m_count;                // +0x0C
};
struct CoverEntryGiven { const CoverGiven* m_cover; };   // +0x04

// One with only its textures' moves and places.
const game::Material* material_that_moves(const MaterialGiven* given);

struct ParticlesGiven {
    const ObjectGiven* m_effect;     // +0x04, only asked without a node
    const NodeGiven* m_node;         // +0x0C
};

void draw_given_object(const ItemGiven* item);
void draw_given_cover(const CoverEntryGiven* entry, bool (*is_there)());   // asked of each model as it is drawn
void draw_given_particles(game::Drawer& drawer, const ParticlesGiven* given);
void draw_given_node(game::Drawer& drawer, const NodeGiven& given, bool only_mesh, bool without_fog);

}  // namespace msr
