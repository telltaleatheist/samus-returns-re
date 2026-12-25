// What the scene's passes are given to show, as far as the passes look into it. docs/scene.md.
#pragma once
#include <cstdint>

namespace msr::game {

struct ScenePass;
struct CameraView;   // what a camera keeps for drawing: its matrices, and the space it sees

// What an item is, a bit each. docs/graphics.md, "How a frame is drawn".
enum ItemKind : uint16_t { kScreenPictureItem = 0x80, kSpriteItem = 0x100, kTextItem = 0x200 };

// What an object is drawn by: a ScreenPicture, a FlatSprite, a FlatText or another, by the item's kind.
struct ItemHolder {
    void* m_drawn;       // +0x44
};

// What an object gives the drawer.
struct DrawnItem {
    uint16_t m_kind;         // +0x00
    uint16_t m_part;         // +0x02, bits too; an item with none isn't drawn
    ItemHolder* m_holder;    // +0x04
};

struct SceneCamera {
    const CameraView* m_view;   // +0xD8
};

class PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0x04;   // what the passes know of it: its functions

    virtual ~PassObject() = default;
    virtual void make_ready(bool now) = 0;    // +0x30
    virtual DrawnItem* item() = 0;            // +0x44
};

// The objects of a layer.
class PassObjects {
 public:
    static constexpr uint32_t k3dsSize = 0x04;   // what the passes know of it: its functions

    virtual ~PassObjects() = default;
    virtual void begin_frame() = 0;                        // +0x10
    virtual void step(float delta) = 0;                    // +0x14
    virtual PassObject* const* all(uint32_t* count) = 0;   // +0x34
};

// What a pass shows: objects, and the camera they are seen by.
struct SceneLayer {
    PassObjects* m_objects;        // +0x04
    const SceneCamera* m_camera;   // +0x08, null: the layer neither steps nor draws
    ScenePass* m_pass;             // +0x0C
    uint32_t m_first_items;        // +0xF4, how many; with any of either, the pool's items are looked through
    uint32_t m_second_items;       // +0x10C
    bool m_only_seen;              // +0x140, the pass's
    bool m141;                     // +0x141
};

// Where on the screen, and between which depths.
struct PassView {
    uint32_t m_x;         // +0x00
    uint32_t m_y;         // +0x04
    uint32_t m_width;     // +0x08
    uint32_t m_height;    // +0x0C
    float m_nearest;      // +0x10
    float m_farthest;     // +0x14
};

// A pass's own part of a draw.
struct PassLook {
    float clear_color[3];
    float clear_depth;
    const PassView* view;
    bool clears_color;
    bool clears_depth;
};

}  // namespace msr::game
