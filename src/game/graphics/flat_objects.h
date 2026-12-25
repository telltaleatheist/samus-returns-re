// The things of a flat layer: all of them, those shown in the order they are drawn, and those that step. docs/scene.md.
#pragma once
#include "game/graphics/scene_objects.h"

namespace msr::game {

// vtable 0x006E8864
class FlatObjects : public PassObjects {
 public:
    static constexpr uint32_t k3dsSize = 0x5024;
    static constexpr uint32_t kRoom = 0x800, kShownRoom = 0x400;

    explicit FlatObjects(SceneLayer* layer) : m_layer(layer) {}   // @ 0x001D4FBC
    void begin_frame() override {}                     // @ 0x00583258
    void step(float delta) override;                   // @ 0x0058325C
    // FIX (A): what there is no room for is left out.
    bool add(PassObject& object) override;             // @ 0x00583300
    bool remove(PassObject& object) override;          // @ 0x00583384
    void show(PassObject& object) override;            // @ 0x00583144
    void hide(PassObject& object) override;            // @ 0x005831D0
    void start_steps(PassObject& object) override;     // @ 0x0058310C
    void stop_steps(PassObject& object) override;      // @ 0x00583184
    PassObject* const* all(uint32_t* count) override;  // @ 0x00583234
    void delete_all() override;                        // @ 0x005830BC
    void order_changed() override { m_order_changed = true; }   // @ 0x00583224

    PassObject* m_all[kRoom];                 // +0x04
    PassObject* m_shown[kShownRoom];          // +0x2004
    PassObject* m_steps[kShownRoom];          // +0x3004
    PassObject* m_stepping[kShownRoom];       // +0x4004, those that stepped when this step began
    uint32_t m_count = 0;                     // +0x5004
    // +0x5008 not kept, 4 bytes: nothing here uses it
    uint32_t m_shown_count = 0;               // +0x500C
    uint32_t m_step_count = 0;                // +0x5010
    uint32_t m_stepping_count = 0;            // +0x5014
    SceneLayer* m_layer;                      // +0x5018
    // +0x501C not kept, 4 bytes: the pass's room
    bool m_order_changed = true;              // +0x5020
};

// The highest m_order first. Those with the same can change places. first, last: which part of `objects`.
void put_in_order(int32_t first, int32_t last, PassObject** objects);   // @ 0x00583734

}  // namespace msr::game
