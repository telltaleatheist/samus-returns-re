// The nodes of the models that a world's pass draws, and their order: solid ones, then see-through ones. docs/graphics.md, "The world's pass".
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

struct DrawnLight;
struct Drawer;
struct Material;
struct ModelObject;
struct ObjectNode;

// One node of one model.
struct WorldEntry {
    static constexpr uint32_t k3dsSize = 0x24;

    uint32_t m_kind;                 // +0x00, 0: a model's
    const ModelObject* m_object;     // +0x04
    uint32_t m_flags;                // +0x08, its material's: 1 solid, 0xE see-through, or both
    const ObjectNode* m_node;        // +0x0C
    const Material* m_material;      // +0x10
    uint32_t m_key;                  // +0x14, the lowest is drawn first; 0: it gets none
    const Matrix* m_place;           // +0x18, the object's
    // +0x1C not kept, 4 bytes: what draws it, 0x0058D8A4 for a model's
    bool m20;                        // +0x20
};

enum class KeyWay : uint32_t { kNone, kNearFirst, kFarFirst, kByMaterial, kFarFirstInGroups };

// @ 0x005DF898. `group` is the material's +0x64. kFarFirstInGroups: by the material for group 0.
uint32_t order_key(KeyWay way, uint32_t drawn_flags, uint32_t order, uint32_t group, uint8_t shader, uint16_t material, const Vector3& at, const Vector3& eye);

struct WorldEntries {
    static constexpr uint32_t k3dsSize = 0x6010;
    static constexpr uint32_t kRoom = 512;

    void clear();                                                      // in 0x0058D224
    void add(const DrawnItem& item);                                   // @ 0x005893F8, a model's nodes that show
    void order_solid(uint32_t drawn_flags);                            // @ 0x0058C9F4, by the shader and the material
    void order_see_through(uint32_t drawn_flags, const Vector3& eye);  // @ 0x0058CBA8, the farthest first
    void sort(int32_t first, int32_t last);                            // @ 0x0058C440. Equal keys come out in the original's order, which isn't the one they had

    WorldEntry m_all[kRoom];              // +0x0000
    uint32_t m_count = 0;                 // +0x4800
    WorldEntry* m_solid[kRoom];           // +0x4804
    uint32_t m_solid_count = 0;           // +0x5004
    WorldEntry* m_see_through[kRoom];     // +0x5008
    uint32_t m_see_through_count = 0;     // +0x5808
    WorldEntry* m_order[kRoom];           // +0x580C, those being drawn
    uint32_t m_order_count = 0;           // +0x600C
};
extern WorldEntries g_world_entries;      // the drawer's from +0x44 on, in the original

void draw_solid(Drawer& drawer, WorldEntries& entries);         // @ 0x0058934C
void draw_see_through(Drawer& drawer, WorldEntries& entries);   // @ 0x0058A694
// @ 0x0058F59C, a whole pass from the clear on. The models with a stencil number aren't ported.
void draw_world(Drawer& drawer, const CameraView& camera, const PassView& view, const List<DrawnLight*>& lights, DrawnItem* const* items, uint32_t count);

}  // namespace msr::game
