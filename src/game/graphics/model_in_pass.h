// A model that a pass shows: the thing that stands in the pass, and the item that the drawer takes. docs/scene.md, "What a layer holds".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/graphics/scene_objects.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

class AnimationPlayer;
struct ModelMotion;
struct ModelObject;

// A color of a material on its way to another.
struct MixChange {                                     // 0x30 bytes
    float m_from[4];                                   // +0x00
    float m_to[4];                                     // +0x10
    float m_left;                                      // +0x20, seconds
    float m_seconds;                                   // +0x24
    uint32_t m_material;                               // +0x28
    uint32_t m_which;                                  // +0x2C
};

struct DrawnModel : DrawnItem {                        // @ 0x00175580
    static constexpr uint32_t k3dsSize = 0x2C8;

    DrawnModel();
    ~DrawnModel();                                     // @ 0x00199668
    DrawnModel(const DrawnModel&) = delete;
    DrawnModel& operator=(const DrawnModel&) = delete;

    ModelObject* model() const { return static_cast<ModelObject*>(m_drawn); }   // null: none
    // A new object of the file's model, which it stands at the middle of, with the sphere around it. The animation that the file has
    // begins. Null: none any more. @ 0x001B8E68
    void show(resource::Resource* file);
    void stop();                                       // @ 0x001992F4, no model and nothing that moves it
    // Its animation, then its joints and meshes. Only while it is shown, or with `hidden_too`. @ 0x001D5504
    void step(float seconds, bool hidden_too = false);
    void step_at_once(float seconds, bool hidden_too);   // @ 0x001D54F4, in any case, and not by the scene's speed
    bool moves() const;                                // +0x2C4, in ours worked out: it has an animation, or its materials have
    void set_in_pool(bool in);                         // @ 0x0017457C, false: its places in the large pool are given back
    // From here on a tree's player has its joints, and steps by itself. It must stay as long as this moves. @ 0x001F8118
    void move_by(AnimationPlayer& player);
    // Where a joint is in the pass. False, and nothing given, without that joint. @ 0x0019E630
    bool joint_place(const StringId& name, Matrix& out);
    bool joint_place(int32_t number, Matrix& out);     // the same by its number. @ 0x001D9AA8
    // Puts that joint there in the pass, until something moves it again. Whether there is that joint. Its parent must be settled. @ 0x00585B80
    bool place_joint(const StringId& name, const Matrix& at);
    int32_t joint_number(const StringId& name);        // -1: there is none. @ 0x005E0A50
    // Where the joint is at rest, from the middle of the model, by its scale but not turned. False without that joint. @ 0x005E0A50, 0x005E0BC0
    bool joint_at_rest(const StringId& name, Matrix& out);
    bool joint_at_rest_in_parent(const StringId& name, Matrix& out) const;   // the same as its model's file has it. @ 0x005E0D10
    // One of a material's three colors, at once or in so many seconds. False without that material.
    bool set_mix_color(const StringId& material, uint32_t which, const float (&color)[4]);   // @ 0x00586048
    void set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]);          // the same by its number. @ 0x005860A4
    bool mix_color(const StringId& material, uint32_t which, float (&out)[4]) const;         // what it is now; `out` stays without that material. @ 0x005E0D98
    // False too when nine others change. @ 0x00586214, 0x00586308
    bool change_mix_color(const StringId& material, uint32_t which, const float (&color)[4], float seconds);
    bool change_mix_color(uint32_t material, uint32_t which, const float (&color)[4], float seconds);   // the same by its number. @ 0x005863D0
    void take_file_colors();                           // @ 0x001F827C, of all its materials; none changes any more, nor by the file's animations
    void move(ObjectPlace& to);                        // @ 0x001D53C8, the sphere grows with the largest of the three scales
    void set_scale(const Vector3& scale);              // @ 0x005864A4, the same
    void step_changes(float seconds);                  // @ 0x001E9328
    void set_corner_lights(bool on);                   // @ 0x00586150, of all its materials; on for each new model

    Bounds m_bounds;                                   // +0x08
    bool m_shown = false;                              // +0x40, off: its animations rest
    void* m_drawn = nullptr;                           // +0x44, a ModelObject
    ObjectPlace m_place;                               // +0x48, what the model's object has
    resource::Resource* m_file = nullptr;              // +0xA4, the last one it was given
    ModelMotion* m_motion = nullptr;                   // +0xA8, null while it never had a model
    // +0xAC not kept, 52 bytes: the rest of ModelMotion and a point in it
    MixChange m_changes[9];                            // +0xE0
    // +0x290 not kept, 36 bytes: the changes in their order, those that go on first; ours are moved themselves
    uint32_t m_change_count = 0;                       // +0x2B4, that go on
    uint32_t m_seen_in_step = 0;                       // +0x2B8, g_step_count when it was last seen in one of its places in the large pool
    // +0x2BC not kept, 1 byte: whether it has a model
    bool m_settled = false;                            // +0x2BD, nothing has moved since its joints were settled
    // +0x2BE not kept, 2 bytes: whether it was hidden by itself, and one that keeps it without a pose
    bool m_holds_still = false;                        // +0x2C0, its player isn't its own: someone else steps it
    bool m_in_pool = false;                            // +0x2C1, it can have places in the large pool (item_pools.h), and moves unshown
    bool m_with_scene = true;                          // +0x2C2, its time goes by the scene's speed
    bool m_corner_lights = true;                       // +0x2C3
    // +0x2C4 not kept, 4 bytes: what moves() says
    const uint32_t m_made_as;                          // ours alone: how many were made before it, for the large pool's order
};

// vtable 0x006E8348
class ModelInPass : public PassObject {
 public:
    static constexpr uint32_t k3dsSize = 0xE0;

    ModelInPass();                                     // @ 0x00198718
    ~ModelInPass() override { delete m_item; }         // @ 0x00173A18, 0x0057E694
    ModelInPass(const ModelInPass&) = delete;
    ModelInPass& operator=(const ModelInPass&) = delete;
    void stop() override { m_item->stop(); }           // @ 0x001992EC
    void step(float seconds) override;                 // @ 0x0057E3D8
    // The model once more before its pass steps, by the clock's time and not the scene's. @ 0x00173928, 0x001D54F4
    void step_at_once(float seconds, bool hidden_too);
    void set_place(const Vector3& place);              // +0x18 @ 0x001B67C0
    void set_angles(const Vector3& angles);            // +0x1C @ 0x001B6690, in radians
    void set_scale(const Vector3& scale);              // +0x20 @ 0x0057E4C4
    void set_on(bool on) override;                     // @ 0x00154F18
    void set_shown(bool shown);                        // +0x2C @ 0x00154F9C
    void make_ready(bool now) override;                // @ 0x0057E228
    void set_can_be_unseen(bool can);                  // +0x34 @ 0x001B6664
    void set_steps(bool steps);                        // +0x38 @ 0x0057E388
    void set_sphere(const Bounds& given);              // +0x40 @ 0x001D6284
    DrawnItem* item() override { return m_item; }      // @ 0x005E064C
    void show_file(resource::Resource* file);          // +0x48 @ 0x0057E26C

    DrawnModel* m_item;                                // +0xD8
    bool m_unseen = false;                             // +0xDC
};

}  // namespace msr::game
