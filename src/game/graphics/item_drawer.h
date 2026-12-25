// What draws the items of a pass. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/scene_objects.h"

namespace msr::game {

// Draws a pass's items.
class WorldItemDrawer;

class ItemDrawer {
 public:
    static constexpr uint32_t k3dsSize = 0x04;

    virtual ~ItemDrawer() = default;                    // +0x00, +0x04
    virtual void start() {}                             // +0x08
    virtual void stop() {}                              // +0x0C
    virtual void draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) = 0;   // +0x10
    // The original's have six more, for the fog (+0x18 to +0x2C), of which only the world's do anything.
    virtual WorldItemDrawer* world_drawer() { return nullptr; }
};

// Pictures and texts, in order. Nothing at all for fewer than two items, not even the clear. vtable 0x006E8BF0
class FlatItemDrawer : public ItemDrawer {
 public:
    static constexpr uint32_t k3dsSize = 0x0C;

    explicit FlatItemDrawer(uint32_t screen) : m_screen(screen) {}
    void draw(const PassLook& look, const CameraView* view, DrawnItem* const* items, uint32_t count) override;   // @ 0x0058F2C4

    uint32_t m_screen;                // +0x04
    bool m8 = false;                  // +0x08
    bool m_resets_after = true;       // +0x09, what was set for drawing goes back to its start (0x0058CDB0)
};

// @ 0x00156578, in world_drawer.cpp. The overlay's (vtable 0x006E8C60) isn't ported: ours draws nothing.
ItemDrawer* make_item_drawer(uint32_t screen, bool world, bool overlay);

}  // namespace msr::game
