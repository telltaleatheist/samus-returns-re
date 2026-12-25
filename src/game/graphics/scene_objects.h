// What the scene's passes are given to show, as far as the passes look into it. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/object_place.h"
#include "game/math/matrix.h"

namespace msr::game {

struct ItemHolder;
struct ScenePass;
struct SceneLayer;

// What an item is, a bit each. docs/graphics.md, "How a frame is drawn".
enum ItemKind : uint16_t { kCameraItem = 8, kScreenPictureItem = 0x80, kSpriteItem = 0x100, kTextItem = 0x200 };

// What an object gives the drawer.
struct DrawnItem {
    uint16_t m_kind;         // +0x00
    uint16_t m_part;         // +0x02, bits too; an item with none isn't drawn
    ItemHolder* m_holder;    // +0x04, itself
};

// One that is drawn by a ScreenPicture, a FlatSprite, a FlatText or another, by its kind.
struct ItemHolder : DrawnItem {
    // +0x08 not kept, 60 bytes: a sphere around it
    void* m_drawn;           // +0x44
};

// What a camera sees by. The original's is an object like a model's (vtable 0x006E7930).
struct CameraMatrices {                          // @ 0x0017285C
    static constexpr uint32_t k3dsSize = 0xA8;

    Matrix m_view{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};         // +0x14
    Matrix m_projection{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x54
    // +0x94 not kept, 16 bytes: its place once more, and how strong the 3D is
    bool m_in_rows = false;           // +0xA4, off: the projection has its columns first, as 0x001F6B2C makes it
};

// What a camera keeps for drawing. It is an item too, of a kind that no flat pass draws. Its place, its matrices and the space
// it sees aren't ported.
struct CameraView : DrawnItem {                  // @ 0x001B94C4
    static constexpr uint32_t k3dsSize = 0x1F0;

    CameraView() : DrawnItem{kCameraItem, 1, reinterpret_cast<ItemHolder*>(this)} {}   // it is its own holder; nothing looks there

    // +0x08 not kept, 80 bytes: its matrix, its nearest distance and its angles
    float m_scale = 500.0f;           // +0x58, how far away it still sees
    // +0x5C not kept, 8 bytes: how near, and how it is tilted
    float m_width_by_height = 1.0f;   // +0x64, its pass's
    // +0x68 not kept, 4 bytes: not looked at
    Vector3 m_eye{0, 0, 0};           // +0x6C
    // +0x78 not kept, 12 bytes: which way it looks
    Vector3 m_up{0, 1, 0};            // +0x84
    // +0x90 not kept, 12 bytes: what is to its right
    Vector3 m_target{0, 0, 1};        // +0x9C, where it looks
    // +0xA8 not kept, 108 bytes: copies of these
    CameraMatrices* m_matrices = nullptr;   // +0x114, null: only for flat things
    // +0x118 not kept, 216 bytes: the space it sees
};

// A thing that a pass shows. The functions are those that a camera has, which others may have of their own.
class PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0xD8;

    virtual ~PassObject() = default;
    virtual void stop() {}                      // +0x0C, before its layer deletes it
    virtual void step(float) {}                 // +0x10
    virtual void enter(SceneLayer& layer);      // +0x14 @ 0x0057E948
    virtual void set_on(bool on);               // +0x28 @ 0x00154FF0
    void set_order(int32_t order);              // +0x3C @ 0x0057F2B0, 0x0057ED8C
    virtual void make_ready(bool now) { mCD = now; }   // +0x30 @ 0x0057E6F0
    virtual void v38(bool) {}                   // +0x38
    virtual DrawnItem* item() = 0;              // +0x44

    SceneLayer* m_layer = nullptr;   // +0x04
    // +0x08 not kept, 4 bytes: its name's id
    ObjectPlace m_place;             // +0x0C
    int32_t m_index = -1;            // +0x68, where its layer has it: among all, below among those shown and those that step
    // +0x6C not kept, 60 bytes: the file it was made from, and a sphere around it
    int32_t m_order = 0;             // +0xA8, the highest is drawn first
    // +0xAC not kept, 4 bytes: nothing ported uses it
    int32_t m_shown_index = -1;      // +0xB0
    int32_t m_step_index = -1;       // +0xB4
    // +0xB8 not kept, 20 bytes: its place and size once more
    // +0xCC not kept, 1 byte: set or cleared in every thing of a layer at once (0x001D4F3C)
    bool mCD = true;                 // +0xCD
    bool m_steps = true;             // +0xCE
    // +0xCF not kept, 1 byte: nothing ported uses it
    bool m_shown = true;             // +0xD0
    bool m_on = true;                // +0xD1, off: neither shown nor stepped
    bool m_moved = true;             // +0xD2, its place is told to what is drawn in the next step
    bool m_refilled = true;          // +0xD3, so are the corners
    // +0xD4 not kept, 1 byte: nothing ported uses it

 private:
    void tell_layer();
};

// A camera: a thing of its pass like any other, and what the pass's layer is seen by. vtable 0x006E83A8
class SceneCamera : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0xE0;

    SceneCamera() : m_view(new CameraView) {}   // @ 0x00173AC4
    ~SceneCamera() override { delete m_view; }  // @ 0x0057E9A0
    SceneCamera(const SceneCamera&) = delete;
    SceneCamera& operator=(const SceneCamera&) = delete;
    DrawnItem* item() override;                 // @ 0x005E0654

    CameraView* m_view;              // +0xD8
    // +0xDC not kept, 4 bytes: the same again
};

// The things of a layer.
class PassObjects {
 public:
    static constexpr uint32_t k3dsSize = 0x04;   // what the passes know of it: its functions

    virtual ~PassObjects() = default;
    virtual void begin_frame() = 0;                        // +0x10
    virtual void step(float delta) = 0;                    // +0x14
    virtual bool add(PassObject& object) = 0;              // +0x18
    virtual bool remove(PassObject& object) = 0;           // +0x1C, false when it isn't there
    virtual void show(PassObject& object) = 0;             // +0x20
    virtual void hide(PassObject& object) = 0;             // +0x24
    virtual void start_steps(PassObject& object) = 0;      // +0x28
    virtual void stop_steps(PassObject& object) = 0;       // +0x2C
    virtual PassObject* const* all(uint32_t* count) = 0;   // +0x34, those shown, in the order they are drawn
    virtual void delete_all() = 0;                         // +0x3C with the function at 0x00198CAC
    virtual void order_changed() = 0;                      // +0x40, they are put in order again at the end of the next step
};

// What a pass shows: objects, and the camera they are seen by.
struct SceneLayer {
    static constexpr uint32_t k3dsSize = 0x144;

    SceneLayer();                             // @ 0x001B81E4, one for flat things
    ~SceneLayer() { delete m_objects; }       // @ 0x005823E4
    SceneLayer(const SceneLayer&) = delete;
    SceneLayer& operator=(const SceneLayer&) = delete;

    bool add(PassObject* object);             // @ 0x00198FF8
    bool remove(PassObject* object);          // @ 0x00199050
    void set_camera(SceneCamera* camera);     // @ 0x00199138, which is switched on

    // +0x00 not kept, 4 bytes: its class, which has only this one
    PassObjects* m_objects;                   // +0x04
    SceneCamera* m_camera = nullptr;          // +0x08, null: the layer neither steps nor draws
    ScenePass* m_pass = nullptr;              // +0x0C
    // +0x10 not kept, 224 bytes: what finds its things by name (0x001B7B5C, 0x001D44D0), and one more list
    uint32_t m_first_items = 0;               // +0xF4, how many; with any of either, the pool's items are looked through
    uint32_t m_second_items = 0;              // +0x10C
    // +0xF0 not kept, 4 bytes: the first items
    // +0xF8 not kept, 20 bytes: the rest of their list, and the second items
    // +0x110 not kept, 40 bytes: the rest of theirs, and a list that nothing ported fills
    // +0x138 not kept, 8 bytes: whether it is a world's, and its pass's room
    bool m_only_seen = true;                  // +0x140, the pass's
    bool m141 = false;                        // +0x141
    // +0x142 not kept, 1 byte: only 0x001D4F3C uses it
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
