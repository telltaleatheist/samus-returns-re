// Many small pictures out of one texture, each at a place of its own in the world and turned to the front: the shots, the sparks of a hit. docs/shots.md, "The
// picture of a shot".
#pragma once
#include <cstdint>
#include <vector>

#include "game/graphics/scene_objects.h"

namespace msr::game {

// One of the pictures.
struct Billboard {
    static constexpr uint32_t k3dsSize = 0x24;

    Vector3 m_at{0, 0, 0};              // +0x00
    float m_color[4] = {1, 1, 1, 1};    // +0x0C
    uint8_t m_column = 0;               // +0x1C, which part of the texture
    uint8_t m_row = 0;                  // +0x1D
    int8_t m_across = 0;                // +0x1E, half as wide as it is; below 0: mirrored. Nothing is seen of one with a 0
    int8_t m_up = 0;                    // +0x1F
    uint8_t m_turn = 0;                 // +0x20, 256 is once round
};

struct BillboardCorner {
    static constexpr uint32_t k3dsSize = 0x30;

    Vector3 m_at;                       // +0x00
    Vector3 m_toward;                   // +0x0C
    float m_on_texture[2];              // +0x18
    float m_color[4];                   // +0x20
};

// What the drawer takes.
struct BillboardItem : DrawnItem {      // @ 0x001B9708
    static constexpr uint32_t k3dsSize = 0x2F8;
    static constexpr uint32_t kMost = 0x400;   // *0x0070B530, as many as the sprites' indices are for

    BillboardItem();
    BillboardItem(const BillboardItem&) = delete;
    BillboardItem& operator=(const BillboardItem&) = delete;

    void set_room(uint32_t count) { m_room = count < kMost ? count : kMost; }   // @ 0x00155810
    void set_adds(bool adds);                          // @ 0x001729D4, its light is added to what is behind it, or covers it
    void set_mix_color(uint32_t which, const float (&color)[4]);   // 0x001BE018 and before it
    // They stay the caller's until the next step. @ 0x0013E1FC
    void give(const Billboard* all, uint32_t count);
    void fill();                                       // @ 0x00587194, the corners of those that were given
    uint32_t count_filled() const { return uint32_t(m_corners[m_in_use].size() / 4); }

    const Billboard* m_all = nullptr;                  // +0x214
    uint32_t m_count = 0;                              // +0x218
    uint32_t m_room = 0;                               // +0x21C
    std::vector<BillboardCorner> m_corners[2];         // +0x228, +0x23C: one can be filled while the other is drawn
    uint32_t m_in_use = 0;                             // +0x248
    float m_part[2] = {1, 1};                          // +0x24C, how much of the texture is one picture
    float m_times = 1;                                 // +0x254, how much larger they are than they say
    int32_t m_blend[3] = {0, 6, 7};                    // +0x258, the way, and the shares of the picture and of what is behind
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

// What the game holds them by.
struct HeldBillboards {                                // @ 0x001733DC
    static constexpr uint32_t k3dsSize = 0xF0;

    // +0x00 not kept, 4 bytes: the texture's file
    uint32_t m_marks = 0x1109F001;                     // +0x04
    // +0x08 not kept, 8 bytes: what kind it is once more, and itself
    BillboardsInPass m_object;                         // +0x10

    void give(const Billboard* all, uint32_t count) { m_object.m_item->give(all, count), m_object.m_refilled = true; }
};

}  // namespace msr::game
