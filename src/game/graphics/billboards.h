// Many small pictures out of one texture, each at a place of its own in the world and turned to the front: the shots, the sparks of a hit. docs/shots.md, "The
// picture of a shot".
#pragma once
#include <cstdint>
#include <vector>

#include "game/graphics/billboard.h"
#include "game/graphics/material.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_objects.h"
#include "game/graphics/vertex_format.h"

namespace msr::game {

struct BillboardCorner {
    static constexpr uint32_t k3dsSize = 0x30;

    Vector3 m_at;                       // +0x00
    Vector3 m_toward;                   // +0x0C
    float m_on_texture[2];              // +0x18
    float m_color[4];                   // +0x20
};

// The corners of those that were given last. The original has them for the graphics chip in two buffers more.
struct FilledBillboards {
    static constexpr uint32_t k3dsSize = 0x14;

    FilledBillboards() = default;
    ~FilledBillboards();
    FilledBillboards(const FilledBillboards&) = delete;
    FilledBillboards& operator=(const FilledBillboards&) = delete;

    VertexFormat* m_vertices = nullptr;                // +0x00
    IndexBuffer* m_indices = nullptr;                  // +0x04
    std::vector<BillboardCorner> m_corners;            // +0x08, as many as there is room for
    uint32_t m_count = 0;                              // +0x0C, corners
    // +0x10 not kept, 1 byte: whether they are made
};

// What the drawer takes.
struct BillboardItem : DrawnItem {      // @ 0x001B9708
    static constexpr uint32_t k3dsSize = 0x2F8;
    static constexpr uint32_t kMost = 0x400;   // *0x0070B530, as many as the sprites' indices are for

    BillboardItem();
    ~BillboardItem();
    void make_material();                              // @ 0x00174B44
    void set_picture(const Texture* picture) { m_material.m_pictures[0] = picture; }   // in 0x00587078
    BillboardItem(const BillboardItem&) = delete;
    BillboardItem& operator=(const BillboardItem&) = delete;

    void set_room(uint32_t count);                     // for so many of them, boxes or flat ones. @ 0x00155810
    void set_adds(bool adds);                          // @ 0x001729D4, its light is added to what is behind it, or covers it
    void set_depth_test(bool on) { m_material.m_state.depth_test = on; }   // @ 0x00174A18, the item's +0x2F5 too
    void set_mix_color(uint32_t which, const float (&color)[4]);   // 0x001BE018 and before it
    // They stay the caller's until the next step. @ 0x0013E1FC
    void give(const Billboard* all, uint32_t count);
    void fill();                                       // @ 0x00587194, the corners of those that were given

    ObjectMesh m_mesh;                                 // +0x48
    Material m_material;                               // +0x140
    ObjectNode m_node;                                 // +0x200
    const Billboard* m_all = nullptr;                  // +0x214
    uint32_t m_count = 0;                              // +0x218
    uint32_t m_room = 0;                               // +0x21C
    FilledBillboards m_filled[2];                      // +0x220: one can be filled while the other is drawn
    uint32_t m_in_use = 0;                             // +0x248
    float m_piece[2] = {1, 1};                        // +0x24C, how much of the texture is one picture
    float m_times = 1;                                 // +0x254, how much larger they are than they say
    int32_t m_blend[3] = {0, 6, 7};                    // +0x258, the way, and the shares of the picture and of what is behind
    resource::TextureSettings m_texture{0, {1, 1}, 0, {0, 0}, 0, 0, {1}};   // +0x264
    Shader* m_shader = nullptr;                        // +0x2A0
    bool m_are_boxes = false;                          // +0x2AC, a number there: each is a box with the picture on all sides
    float m_color[4] = {1, 1, 1, 1};                   // +0x2B4, of all
    float m_mix[3][4] = {{1, 1, 1, 1}, {0, 0, 0, 0}, {0.5f, 0.5f, 0.5f, 0.8f}};   // +0x2D4, +0x2E4, +0x2C4
    bool m_twice = false;                              // +0x2F4, drawn once more before, with the last of those colors
    bool m_turned = false;                             // +0x2F6, m_turn counts
    bool m_given = false;                              // +0x2F7, since the last fill
};

// vtable 0x006E85B4
class BillboardsInPass : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0xE0;

    BillboardsInPass() { m_item = new BillboardItem; }   // @ 0x00198A5C
    ~BillboardsInPass() override { delete m_item; }
    void step(float) override;                         // +0x10 @ 0x00580BCC
    void set_can_be_unseen(bool can);                  // @ 0x0013D910
    DrawnItem* item() override { return m_item; }      // +0x44 @ 0x005E0684

    BillboardItem* m_item;                             // +0xD8
    // +0xDC not kept, 4 bytes: the same once more
};

}  // namespace msr::game
