// What the scene's passes are given to show, as far as the passes look into it. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/bounds.h"
#include "game/graphics/object_place.h"
#include "game/math/matrix.h"

namespace msr::game {

struct ItemHolder;
struct ScenePass;
struct SceneLayer;

// What an item is, a bit each. docs/graphics.md, "How a frame is drawn".
enum ItemKind : uint16_t { kModelItem = 2, kCameraItem = 8, kLightItem = 0x10, kEffectItem = 0x20, kScreenPictureItem = 0x80, kSpriteItem = 0x100, kTextItem = 0x200, kBillboardItem = 0x800 };

// What an object gives the drawer.
struct DrawnItem {
    uint16_t m_kind;         // +0x00
    uint16_t m_part;         // +0x02, bits too; an item with none isn't drawn
    ItemHolder* m_holder;    // +0x04, itself
    bool m_beside = false;   // ours alone: in the list for the wider view alone (beside_view.h)
};

// One that is drawn by a ScreenPicture, a FlatSprite, a FlatText or another, by its kind. A model's is a DrawnModel instead.
struct ItemHolder : DrawnItem {
    // +0x08 not kept, 60 bytes: a sphere around it
    void* m_drawn;           // +0x44
};

// What a camera sees by. The original's is an object like a model's (vtable 0x006E7930).
struct CameraMatrices {                          // @ 0x0017285C
    static constexpr uint32_t k3dsSize = 0xA8;

    // +0x00 not kept, 20 bytes: its class, and what the game finds all such objects by
    Matrix m_view{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};         // +0x14
    Matrix m_projection{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // +0x54
    Vector3 m_eye{0, 0, 0};           // +0x94
    // +0xA0 not kept, 4 bytes: the width by the height of the top screen
    bool m_in_rows = false;           // +0xA4, off: the projection has its columns first, as 0x001F6B2C makes it
};

struct Plane {
    Vector3 normal{0, 0, 0};   // +0x00, outward
    float distance = 0;        // +0x0C
};
struct WholePlane {            // a thousand and ten thousand times as large
    int32_t normal[3];         // +0x00
    int32_t distance;          // +0x0C
};

// What a camera keeps for drawing. It is an item too, of a kind that no flat pass draws. docs/scene.md, "The camera".
struct CameraView : DrawnItem {                  // @ 0x001B94C4
    static constexpr uint32_t k3dsSize = 0x1F0;

    CameraView();
    ~CameraView() { delete m_matrices; }
    CameraView(const CameraView&) = delete;
    CameraView& operator=(const CameraView&) = delete;

    void make_matrices();                        // @ 0x00155634, anew
    void set_field(float degrees);               // @ 0x0019997C
    void look_back(const Vector3& eye, float field, float farthest);   // @ 0x00199884, from there against z. It always sees from 10 on
    void look_back(float field, float nearest, float farthest);        // @ 0x0015573C, from where it is
    void set_eye(const Vector3& eye);            // @ 0x0017463C
    void set_target(const Vector3& target);      // @ 0x0017478C
    void set_m44(float x) { if (!m_is_carried) m44 = x; }              // @ 0x00199A6C
    void work_out();                             // @ 0x00586974, 0x005865F0: the matrices and the space it sees

    // +0x08 not kept, 60 bytes: a sphere that nothing gives a size
    float m44 = 1000.0f;              // +0x44, the distance to the target or what 0x00199A6C gives
    float m_height_at_1;              // +0x48, half the height of what it sees at a distance of 1
    float m_width_at_1;               // +0x4C
    float m_field = 45.0f;            // +0x50, how wide it sees, in degrees
    float m_field_down = 45.0f;       // +0x54, in radians from the first set_field on
    float m_scale = 100000.0f;        // +0x58, how far away it still sees
    float m_nearest = 100.0f;         // +0x5C
    float m_roll = 0.0f;              // +0x60, in radians
    float m_width_by_height = 1.0f;   // +0x64, its pass's
    float m_distance = 1000.0f;       // +0x68, from the eye to the target, 1 at least
    Vector3 m_eye{0, 0, 0};           // +0x6C
    Vector3 m_ahead{0, 0, 1};         // +0x78, one long
    Vector3 m_up{0, 1, 0};            // +0x84
    Vector3 m_right{1, 0, 0};         // +0x90
    Vector3 m_target{0, 0, 1};        // +0x9C, where it looks
    Vector3 m_carried_eye{0, 0, 0};      // +0xA8, for a camera that something else carries: all this by the carrier's place
    Vector3 m_carried_target{0, 0, 0};   // +0xB4
    float m_carried_roll = 0.0f;         // +0xC0
    float m_carried_field = 0.0f;        // +0xC4, in radians, downward
    Vector3 m_carrier{0, 0, 0};          // +0xC8
    Vector3 m_carrier_angles{0, 0, 0};   // +0xD4
    // +0xE0 not kept, 52 bytes: what the matrices were made of
    CameraMatrices* m_matrices = nullptr;   // +0x114, null until make_matrices(): only for flat things
    Plane m_sides[6] = {};            // +0x118: up, down, left, right, far, near
    WholePlane m_whole_sides[6];      // +0x178
    WholePlane m_beside_sides[2]{};   // ours alone: the left and the right one of the wider view (beside_view.h)
    // The field once more, a degree wider on each side, by which the pools' things are tried first.
    float m_sine;                     // +0x1D8
    float m_cosine;                   // +0x1DC
    float m_cosine_inverse;           // +0x1E0
    float m_cosine_squared;           // +0x1E4
    float m_tangent;                  // +0x1E8
    bool m_keeps_target = false;      // +0x1EC, looks at the same point wherever it goes
    bool m_was_carried = false;       // +0x1ED, at the last work_out()
    bool m_is_carried = false;        // +0x1EE

 private:
    void turn_axes();                 // @ 0x001996EC
    void aim(const Vector3& way);     // the direction and the distance from the way to the target
    Vector3 ahead_by(float distance) const;
    void find_sides();                // @ 0x005865F0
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
    virtual void make_ready(bool now) { m_seen = now; }   // +0x30 @ 0x0057E6F0, before it is drawn; false: the camera doesn't see it
    virtual void v38(bool) {}                   // +0x38
    virtual DrawnItem* item() = 0;              // +0x44

    SceneLayer* m_layer = nullptr;   // +0x04
    // +0x08 not kept, 4 bytes: its name's id
    ObjectPlace m_place;             // +0x0C
    int32_t m_index = -1;            // +0x68, where its layer has it: among all, below among those shown and those that step
    // +0x6C not kept, 4 bytes: the file it was made from
    Bounds m_bounds;                 // +0x70
    int32_t m_order = 0;             // +0xA8, the highest is drawn first
    // +0xAC not kept, 4 bytes: nothing ported uses it
    int32_t m_shown_index = -1;      // +0xB0
    int32_t m_step_index = -1;       // +0xB4
    // +0xB8 not kept, 20 bytes: its place and size once more
    bool m_left_out = false;         // +0xCC, set or cleared in every thing of a layer at once (SceneLayer::leave_out)
    bool m_seen = true;              // +0xCD, by the camera, when it was last looked for
    bool m_steps = true;             // +0xCE
    bool m_can_be_unseen = true;     // +0xCF, off: drawn wherever the camera looks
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
    void step(float) override;                  // @ 0x0057E82C
    void set_place(const Vector3& place);       // @ 0x00198984
    void set_angles(const Vector3& angles);     // @ 0x0057E6FC, in radians
    Vector3 place();                            // @ 0x001ED108, while it is carried the one it was carried to
    void look_back(const Vector3& eye, float field, float farthest);   // @ 0x00173A70
    void look_at(const Vector3& target);        // @ 0x0012A760, from its place
    void look_along(const Vector3& way);        // @ 0x001B6890, from its place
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
    virtual void leave_out(bool out) = 0;                  // +0x3C with the functions at 0x00581F64 and 0x00581F7C, whether shown or not
    virtual void order_changed() = 0;                      // +0x40, they are put in order again at the end of the next step
};

// What a layer has besides its things, and gives back before them.
struct LayerGroups {
    virtual ~LayerGroups() = default;
};

// What a pass shows: objects, and the camera they are seen by.
struct SceneLayer {
    static constexpr uint32_t k3dsSize = 0x144;

    explicit SceneLayer(bool world = false);  // @ 0x001B81E4
    ~SceneLayer();                            // @ 0x005823E4
    SceneLayer(const SceneLayer&) = delete;
    SceneLayer& operator=(const SceneLayer&) = delete;

    bool add(PassObject* object);             // @ 0x00198FF8
    bool remove(PassObject* object);          // @ 0x00199050
    void set_camera(SceneCamera* camera);     // @ 0x00199138, which is switched on
    void leave_out(bool out);                 // everything that it has now isn't drawn, or is again. @ 0x001D4F3C

    // +0x00 not kept, 4 bytes: its class, which has only this one
    PassObjects* m_objects;                   // +0x04
    SceneCamera* m_camera = nullptr;          // +0x08, null: the layer neither steps nor draws
    ScenePass* m_pass = nullptr;              // +0x0C
    LayerGroups* m_groups = nullptr;          // ours alone: a level's scenery (world/scenery.h), which the original has from +0x10 on
    // +0x10 not kept, 224 bytes: what finds its things by name (0x001B7B5C, 0x001D44D0), its groups, and what is being turned on
    uint32_t m_first_items = 0;               // +0xF4, how many the layer has; with any of either, the large pool is looked through
    uint32_t m_second_items = 0;              // +0x10C
    // +0xF0 not kept, 4 bytes: the first items, which m_groups has
    // +0xF8 not kept, 20 bytes: the rest of their list, and the second items
    // +0x110 not kept, 40 bytes: the rest of theirs, and a list that nothing ported fills
    // +0x138 not kept, 8 bytes: whether it is a world's, and its pass's room
    bool m_only_seen = true;                  // +0x140, the pass's
    bool m141 = false;                        // +0x141
    // +0x142 not kept, 1 byte: what leave_out() was given last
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
