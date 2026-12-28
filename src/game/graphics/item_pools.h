// Two pools of things in the world that the camera may see, made once at the start. The large one has a level's scenery that stands in many places:
// one model, drawn once for each. What the small one has wasn't identified. docs/scene.md, "The pools".
#pragma once
#include <cstdint>

#include "game/graphics/bounds.h"
#include "game/math/matrix.h"

namespace msr::game {

struct CameraView;
struct DrawnModel;
struct SceneLayer;

struct PoolItem {                 // @ 0x001759A8, 0x00175750
    static constexpr uint32_t k3dsSize = 0x84;

    void* m_owner = nullptr;      // +0x00, in the large pool the DrawnModel that is drawn there
    Matrix m_place{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x04
    Bounds m_bounds;              // +0x44
    int32_t m_index = -1;         // +0x7C, among those taken
    int32_t m_used_index = -1;    // +0x80, among those that are on; below 0: off
};

// vtable 0x006E8CA8
struct LargeItemPool {
    static constexpr uint32_t k3dsSize = 0x155D2C;
    static constexpr uint32_t kRoom = 10000;

    LargeItemPool();                      // @ 0x00156990
    virtual ~LargeItemPool();             // @ 0x005915FC
    void reset();                         // @ 0x00156930, every item free
    void end_layer();                     // @ 0x001B9864
    // One more place for the model; null when all are taken. @ 0x001D5E58
    PoolItem* take(DrawnModel& owner, const Matrix& place, bool on);
    void turn(PoolItem& item, bool on);   // @ 0x001F86F4
    static void move(PoolItem& item, const Matrix& place);   // @ 0x001E9680
    void give_back(PoolItem& item);       // @ 0x001D5B54
    void give_back_all(const DrawnModel& owner);   // @ 0x0019B024
    void set_on(bool on) {                // off: nothing in it is seen. @ 0x001D5E3C
        m_on = on;
        if (!on) m_seen_count = m_beside_count = 0;
    }
    void find_seen(const CameraView& view);        // @ 0x001B9958, and moves on the models that are seen

    PoolItem* m_free[kRoom];              // +0x04
    PoolItem m_items[kRoom];              // +0x9C44
    PoolItem* m_used[kRoom];              // +0x14C084
    PoolItem** m_seen;                    // +0x155CC4, room for as many
    void* m_seen_owners[20];              // +0x155CC8, only those that move
    uint32_t m_seen_owner_count = 0;      // +0x155D18
    uint32_t m_taken = 0;                 // +0x155D1C
    uint32_t m_seen_count = 0;            // +0x155D20
    uint32_t m_beside_count = 0;          // ours alone: in m_seen after those: only the wider view has them (beside_view.h)
    uint32_t m_used_count = 0;            // +0x155D24
    bool m_held = false;                  // +0x155D28, what is seen stays as it was
    bool m_on = true;                     // +0x155D29
};

// One more of the model in the layer, null when it isn't one for the pool or all are taken; and gone from there. @ 0x001E96A8, 0x001E9618, 0x00209988
PoolItem* add_large_item(SceneLayer& layer, DrawnModel& owner, const Matrix& place, bool on);
void drop_large_item(SceneLayer& layer, PoolItem& item);   // @ 0x001D61E4, 0x00209A3C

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
