// Two pools of things in the world that the camera may see, made once at the start. What they are wasn't identified: none was
// used in what was read so far. docs/scene.md.
#pragma once
#include <cstdint>

namespace msr::game {

struct CameraView;

// vtable 0x006E8CD8
struct ItemBounds {
    static constexpr uint32_t k3dsSize = 0x38;

    virtual ~ItemBounds();

    float m_radius = 0.0f;        // +0x04
    float m_center[3] = {};       // +0x08
    float m14[4] = {};            // +0x14
    uint32_t m24[4] = {};         // +0x24
    bool m34 = true;              // +0x34
    bool m35 = false;             // +0x35
};

struct PoolItem {                 // @ 0x001759A8, 0x00175750
    static constexpr uint32_t k3dsSize = 0x84;

    void* m_owner = nullptr;      // +0x00
    float m_place[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};   // +0x04
    ItemBounds m_bounds;          // +0x44
    int32_t m7C = -1;             // +0x7C
    int32_t m80 = -1;             // +0x80
};

// vtable 0x006E8CA8
struct LargeItemPool {
    static constexpr uint32_t k3dsSize = 0x155D2C;
    static constexpr uint32_t kRoom = 10000;

    LargeItemPool();                      // @ 0x00156990
    virtual ~LargeItemPool();             // @ 0x005915FC
    void reset();                         // @ 0x00156930, every item free
    void end_layer();                     // @ 0x001B9864

    PoolItem* m_free[kRoom];              // +0x04
    PoolItem m_items[kRoom];              // +0x9C44
    PoolItem* m_used[kRoom];              // +0x14C084
    PoolItem** m_seen;                    // +0x155CC4, room for as many
    void* m_seen_owners[20];              // +0x155CC8
    uint32_t m_seen_owner_count = 0;      // +0x155D18
    uint32_t m_taken = 0;                 // +0x155D1C
    uint32_t m_seen_count = 0;            // +0x155D20
    uint32_t m_used_count = 0;            // +0x155D24
    bool m_held = false;                  // +0x155D28, what is seen stays as it was
    bool m_on = true;                     // +0x155D29
};

// vtable 0x006E8C98
struct SmallItemPool {
    static constexpr uint32_t k3dsSize = 0x91AC;
    static constexpr uint32_t kRoom = 256;

    SmallItemPool() = default;            // @ 0x001568D8
    virtual ~SmallItemPool();             // @ 0x005915AC
    void reset();                         // @ 0x0015688C
    void find_seen(const CameraView* view);   // @ 0x00156564
    void end_layer();                     // @ 0x001B97E4

    bool m_on = true;                     // +0x04
    PoolItem* m_free[kRoom];              // +0x08
    PoolItem m_items[kRoom];              // +0x408
    PoolItem* m_seen[kRoom];              // +0x8808
    PoolItem* m_used[kRoom];              // +0x8C08
    uint32_t m_taken = 0;                 // +0x9008
    uint32_t m_seen_count = 0;            // +0x900C
    uint32_t m_used_count = 0;            // +0x9010
    bool m_held = false;                  // +0x9014
    void* m_seen_owners[100];             // +0x9018
    uint32_t m_seen_owner_count = 0;      // +0x91A8
};

extern LargeItemPool* g_large_items;      // @ 0x0076F358
extern SmallItemPool* g_small_items;      // @ 0x0076F350

}  // namespace msr::game
