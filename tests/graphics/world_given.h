// A model with its materials and meshes as the 3DS has them, for test_world_pass.py. Ours hold lists and more, which the harness can't lay out:
// world_stand_ins.cpp makes them from these.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/graphics/drawer.h"
#include "game/graphics/world_entries.h"

namespace msr {
struct ShaderNumber { int32_t m_number; };   // +0x28
struct ColorGiven { float m_parts[4]; };   // +0x00
struct MaterialGiven {
    const ShaderNumber* m_shader;    // +0x04
    const ColorGiven* m_color;       // +0x24, only of one over models
    uint32_t m_group;                // +0x64
    uint32_t m_flags;                // +0x74
    uint32_t m_number;               // +0xA4
    uint8_t m_depth_write;           // +0xBB, only of one over models
};
struct PartGiven { const void* m_indices; };   // +0x04
struct MeshGiven {
    const void* m_vertices;          // +0x00, both only of an effect's
    const PartGiven* m_parts;        // +0x0C
    Vector3 m_middle;                // +0x38
    float m_radius;                  // +0x50
};
struct NodeGiven {
    static constexpr uint32_t k3dsSize = 0x14;
    const MeshGiven* m_mesh;         // +0x00
    const MaterialGiven* m_material; // +0x04
    void* m_id;                      // +0x08
    uint32_t m0C;                    // +0x0C
    uint8_t m10;                     // +0x10
    uint8_t m11;                     // +0x11
};
struct ModelGiven {
    uint32_t m_number;               // +0x14
    uint32_t m_count;                // +0x28
    const NodeGiven* m_nodes;        // +0x2C
    Matrix m_place;                  // +0x40
};

struct PicturesNumbers {             // an item of small pictures, which is its own holder
    NodeGiven m_node;                // +0x200
    uint32_t m_count;                // +0x218
    uint8_t m_twice;                 // +0x2F4
};

struct EffectGiven {
    uint32_t m_count;                // +0x1C
    const NodeGiven* const* m_nodes; // +0x30
    uint32_t m_flags;                // +0x80
    uint8_t m_alive;                 // +0xE5
    uint8_t m_seen;                  // +0xE6
};
struct EffectItemGiven {
    const EffectGiven* m_drawn;      // +0x44
    uint8_t mA8;                     // +0xA8
};

struct CoverGiven {                  // an item with a material over models
    const MaterialGiven* m_material; // +0x4C
    uint32_t m_count;                // +0x54
};

struct OwnerGiven { const ModelGiven* m_drawn; };   // +0x44
struct SeenGiven {                   // one of the large pool's
    const OwnerGiven* m_owner;       // +0x00
    Matrix m_place;                  // +0x04
};

// Ours of an item with a material over models, by its number.
game::DrawnItem* cover_of(const game::DrawnItem& item, uint32_t which);
// The items' m_drawn are ModelGiven.
void draw_given(game::Drawer& drawer, const game::CameraView& camera, const game::PassView& view, game::DrawnItem* const* items, uint32_t count, const List<game::DrawnItem*>* depth_first = nullptr,
                const SeenGiven* const* seen = nullptr, uint32_t seen_count = 0);

}  // namespace msr
