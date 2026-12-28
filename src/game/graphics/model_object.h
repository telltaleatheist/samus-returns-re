// A thing at play that is made from a loaded resource, and the one for a model. docs/models.md, "Materials and nodes at play".
#pragma once
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include "game/graphics/material.h"
#include "game/graphics/object_mesh.h"
#include "game/graphics/skeleton.h"

namespace msr::resource {
class GraphicsResource;
class Resource;
}

namespace msr::game {

// Vtable 0x6E7900.
struct LoadedObject {
    LoadedObject() = default;                                 // @ 0x001B5330
    virtual ~LoadedObject() = default;                        // @ 0x005571C4
    LoadedObject(const LoadedObject&) = delete;
    LoadedObject& operator=(const LoadedObject&) = delete;

    void set_resource(resource::Resource* resource);          // @ 0x001B52FC. It takes no use of it. Null: only forgets the one it had

    resource::Resource* m_resource = nullptr;                 // +0x04
    resource::GraphicsResource* m_graphics = nullptr;         // +0x08, the same one, by what it is (0x001B4FAC)
    StringId m_name;                                          // +0x0C
    // +0x10 not kept, 4 bytes: 0x600D600D while it is there

 private:
    virtual void fill() = 0;                                  // +0x0C
};

struct ObjectMeshId {
    static constexpr uint32_t k3dsSize = 0x08;

    StringId m_name;                                          // +0x00
    bool m_shown = true;                                      // +0x04, or so it looks
    bool m_shown_before = true;                               // +0x05, while a part of the model is drawn alone (ModelCover::begin)
};

// What is drawn: a mesh in a material.
struct ObjectNode {
    static constexpr uint32_t k3dsSize = 0x14;

    ObjectMesh* m_mesh = nullptr;                             // +0x00
    Material* m_material = nullptr;                           // +0x04
    ObjectMeshId* m_id = nullptr;                             // +0x08, null: none
    uint32_t m0C = 0;                                         // +0x0C, the file's +0x10
    uint8_t m10 = 1;                                          // +0x10, the file's +0x0C
    uint8_t m11 = 1;                                          // +0x11
};

// Vtable 0x6E7890.
struct ModelObject : LoadedObject {
    static constexpr uint32_t k3dsSize = 0x53C;
    static constexpr uint32_t kMovedMaterials = 22;

    ModelObject() { all().insert(this); }                     // @ 0x001D3C08
    ~ModelObject() override { all().erase(this); }            // @ 0x00556D48, 0x0055404C
    // Whether a model that something has the address of is still there. @ 0x0021BEB4
    static bool is_there(const ModelObject* model) { return all().contains(model); }
    static std::unordered_set<const ModelObject*>& all() { static auto& models = *new std::unordered_set<const ModelObject*>; return models; }   // *0x0076F338

    void settle();                                            // @ 0x001E687C, its joints and what they move, when a joint has moved
    void step(float seconds);                                 // @ 0x001D3B78, settles it, and moves its materials on, once in a step of the game
    int32_t find_material(const StringId& name) const;        // the last of that name, below 0 for none. @ 0x0019E400
    // One of the three colors of a material becomes this one, unless an animation of the file moves it. @ 0x001F73BC
    void set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]);
    void animate_materials_again() { for (const auto& each : m_material_animations) if (each) each->m_time = 0; }   // from their first frame. @ 0x001F823C
    ObjectMeshId* find_id(uint32_t name);                     // inline in 0x00553400: the last with that hash, null for none

    uint32_t m_triangles = 0;                                 // +0x14
    uint32_t m_bent_triangles = 0;                            // +0x18, of those the ones in parts that take how far their joints have moved
    std::vector<ObjectNode> m_nodes;                          // +0x28, +0x2C
    std::vector<ObjectMesh> m_meshes;                         // +0x1C, +0x30
    std::vector<Material> m_materials;                        // +0x20, +0x34, in the file's order
    std::vector<std::unique_ptr<MaterialAnimation>> m_material_animations;   // +0x24, +0x38, null for one with nothing to move
    std::unique_ptr<Skeleton> m_skeleton;                     // +0x3C
    Matrix m40{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x40
    uint32_t m_flags = 0;                                     // +0x80, those of all its materials
    uint32_t m84 = 0;                                         // +0x84
    uint32_t m_moved_in = 0;                                  // +0x88, the step of the game in which its materials last moved
    // +0x8C not kept, 48 bytes: the materials' numbers in a table by name
    std::vector<ObjectMeshId> m_ids;                          // +0xBC, 48 bytes: a table by the names' hashes
    // +0xEC not kept, 48 bytes: a table of the names at the file's +0x28, which has none in any of the game's
    float m_mix[kMovedMaterials][3][4]{};                     // +0x11C, room for materials' colors that are set at play (0x001F73BC)

 private:
    void fill() override;                                     // @ 0x00553F9C, 0x00553400
};

}  // namespace msr::game
