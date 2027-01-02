// The nodes of the models that a world's pass draws, and their order: solid ones, then see-through ones. docs/graphics.md, "The world's pass".
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

struct DrawnLight;
struct Drawer;
struct Material;
struct ModelCover;
struct ModelObject;
struct ObjectNode;
struct PoolItem;

// What draws an entry. The original has the function.
enum class EntryWay : uint32_t {
    kModel,                          // 0x0058D8A4
    kParticles,                      // 0x0058DB8C
    kBillboards,                     // 0x0058D740
    kBillboardsTwice,                // 0x0058D940
    kCover                           // 0x0058DA7C
};

// One node of one model, or all the small pictures of one item.
struct WorldEntry {
    static constexpr uint32_t k3dsSize = 0x24;

    uint32_t m_kind;                 // +0x00, 0: a model's, 5: an effect's, 6: a material over models, 8: small pictures
    void* m_drawn;                   // +0x04, a ModelObject or, of kind 6, a ModelCover; null for pictures and effects, where the original has the node once more, or the effect
    uint32_t m_flags;                // +0x08, its material's, or of all of an effect's: 1 solid, 0xE see-through, or both
    const ObjectNode* m_node;        // +0x0C, of kind 6 null like its material
    const Material* m_material;      // +0x10
    uint32_t m_key;                  // +0x14, the lowest is drawn first; 0: it gets none
    const Matrix* m_place;           // +0x18, the object's; null: none
    EntryWay m_way;                  // +0x1C
    bool m20;                        // +0x20
    bool m_beside = false;           // ours alone: for the wider view alone (beside_view.h)
};

enum class KeyWay : uint32_t { kNone, kNearFirst, kFarFirst, kByMaterial, kFarFirstInGroups };

// @ 0x005DF898. `group` is the material's +0x64. kFarFirstInGroups: by the material for group 0.
uint32_t order_key(KeyWay way, uint32_t drawn_flags, uint32_t order, uint32_t group, uint8_t shader, uint16_t material, const Vector3& at, const Vector3& eye);

// A node of a model that stands in many places, in one of them.
struct RepeatedEntry {
    static constexpr uint32_t k3dsSize = 0x08;

    const ObjectNode* m_node;        // +0x00
    const Matrix* m_place;           // +0x04
};
struct RepeatedEntries {
    static constexpr uint32_t k3dsSize = 0x964;
    static constexpr uint32_t kRoom = 299;

    RepeatedEntry m_all[kRoom + 1];  // +0x00, the last is never used
    uint32_t m_count = 0;            // +0x960
};

struct WorldEntries {
    static constexpr uint32_t k3dsSize = 0x7788;
    static constexpr uint32_t kRoom = 512;

    void clear();                                                      // in 0x0058D224
    // What shows of a model, an effect or small pictures. An effect's corners are turned to the camera here. @ 0x005893F8
    void add(const DrawnItem& item, const CameraView& camera);
    void add_repeated(PoolItem* const* seen, uint32_t count);          // @ 0x0058AC30, the first 300, those of a model together
    void order_solid(uint32_t drawn_flags);                            // @ 0x0058C9F4, by the shader and the material
    void order_see_through(uint32_t drawn_flags, const Vector3& eye);  // @ 0x0058CBA8, the farthest first
    void sort_all();   // ours: those of the wider view alone apart, and then put between the others, which keep the order that they have without them
    void sort(int32_t first, int32_t last);                            // @ 0x0058C440. Equal keys come out in the original's order, which isn't the one they had

    void add(const WorldEntry& entry);                                 // in 0x005893F8

    WorldEntry m_all[kRoom];              // +0x0000
    uint32_t m_count = 0;                 // +0x4800
    WorldEntry* m_solid[kRoom];           // +0x4804
    uint32_t m_solid_count = 0;           // +0x5004
    WorldEntry* m_see_through[kRoom];     // +0x5008
    uint32_t m_see_through_count = 0;     // +0x5808
    WorldEntry* m_order[kRoom];           // +0x580C, those being drawn
    uint32_t m_order_count = 0;           // +0x600C
    // +0x6010 not kept, 1200 bytes: how many of each model
    RepeatedEntries m_solid_repeated;     // +0x64C0
    RepeatedEntries m_see_through_repeated;   // +0x6E24
};
extern WorldEntries g_world_entries;      // the drawer's from +0x44 on, in the original

// The place moves from one to the next, the rest is told once for each node. @ 0x0058B4EC
void draw_repeated(Drawer& drawer, const RepeatedEntries& entries);
void draw_solid(Drawer& drawer, WorldEntries& entries);         // @ 0x0058934C
void draw_see_through(Drawer& drawer, WorldEntries& entries);   // @ 0x0058A694
// @ 0x0058F59C, a whole pass from the clear on. `depth_first`: materials over models that write depth, drawn before all else and into the depth alone.
void draw_world(Drawer& drawer, const CameraView& camera, const PassView& view, const List<DrawnLight*>& lights, const List<DrawnItem*>& depth_first, DrawnItem* const* items, uint32_t count);

}  // namespace msr::game
