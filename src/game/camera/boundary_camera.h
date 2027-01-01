// A controller that keeps what the camera sees inside the region where the one it follows is. docs/scene.md, "What keeps the camera in a region".
#pragma once
#include <array>
#include <cstdint>

#include "game/camera/camera_controller.h"
#include "game/math/vector2.h"

namespace msr::game {

class Collider;

// vtable 0x006D3228
class CCameraBoundaryCtrl : public CCameraCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x154;
    static CClass s_class;   // @ 0x0078E400
    static void declare(Declare<CCameraBoundaryCtrl>&) {}            // @ 0x0035B0F4
    const CClass* get_class() const override { return &s_class; }

    CCameraBoundaryCtrl() = default;                                 // @ 0x0035D5BC

    void aim(float delta, bool jumps) override;                      // @ 0x0035D504
    void step(float delta) override;                                 // @ 0x0035D4E8
    virtual void look_for() {}                                       // the place it follows. vtable +0x78. @ 0x0035B0CC
    virtual void come_nearer(float delta, bool jumps);               // to that. vtable +0x7C. @ 0x0035BB34
    virtual void look_at_followed(bool jumps);                       // vtable +0x80. @ 0x0035D220
    // What it looks at, and where it stands, from the place it follows.
    virtual Vector3 target_offset() const { return {0, 0, 0}; }      // vtable +0x88, +0x8C, +0x90. @ 0x0035B0E8
    virtual Vector3 eye_offset() const { return {0, 0, m_distance}; }   // vtable +0x94, +0x98, +0x9C. @ 0x0035BB2C
    // How much higher than the region lets it the camera stands now, what it is to be and is after this step, and the most it ever is.
    virtual float lift() const { return 0; }                         // vtable +0xA0
    virtual void take_lift(float to, float now) { (void)to, (void)now; }   // vtable +0xA4
    virtual float most_lift() const { return 0; }                    // vtable +0xA8
    virtual bool changes_region_fast() const { return false; }       // vtable +0xAC
    // Which region the followed place is in becomes its part's m_region, and the sub-area that has it is entered; the one it has stays while it holds
    // `place`. outside: it is in none, and the last one stays. True when a smooth crossing into its sub-area is under way.
    // vtable +0xB4. @ 0x0035BB8C
    virtual bool find_region(const Vector3& place, bool& outside);

    virtual void be_there() { m_followed = m_wants_to_follow, m_distance = m_wants_distance; }   // at once. vtable +0x84. @ 0x0035C23C

    virtual bool eases_push() const { return false; }                // what brings it into the region comes step by step. vtable +0xB0. @ 0x0035C230

    // What it sees where the followed place is.
    enum Corner { kRightTop, kLeftTop, kRightBottom, kLeftBottom };
    Vector3 m_corners[4]{};                  // +0x9C
    // +0xCC not kept, 48 bytes: twelve numbers, 0, that nothing was seen to read
    Vector3 m_followed{0, 0, 0};             // +0xFC
    Vector3 m_wants_to_follow{0, 0, 0};      // +0x108, where m_followed goes
    float m_distance_before = 0;             // +0x114, from where m_distance goes
    float m_distance = 0;                    // +0x118
    float m_wants_distance = 0;              // +0x11C
    float m_distance_speed = 1.0f;           // +0x120, of m_distance, for a class of its own
    float m_last_push_share = 0.01f;         // +0x124, how much of the last push is in the next, if it eases
    bool m_keeps_to_region = true;           // +0x128
    bool m_stands_still = false;             // +0x129
    Vector3 m_last_wanted{0, 0, 0};          // +0x12C, m_wanted's position the last time
    Vector2 m_last_push{0, 0};               // +0x138
    Vector2 m_push{0, 0};                    // +0x140, what brought the corners into the region
    bool m_was_held = false;                 // +0x148, SubAreas::m_camera_is_held the last time
    bool m_region_changed = false;           // +0x149
    bool m_change_waits = false;             // +0x14A, for the next time
    bool m_holds_x = false;                  // +0x14B, it stayed where it was, as only the push changed much
    bool m_holds_y = false;                  // +0x14C
    // +0x14D not kept, 3 bytes: nothing
    const Collider* m_last_region = nullptr;   // +0x150, only compared

 protected:
    void keep_inside(Vector3& target);                               // @ 0x0035C85C
    using Corners = std::array<Vector3, 4>;
    static constexpr Vector2 kUnminded{40.0f, 24.0f};                // so much at each side of what it sees isn't counted. @ 0x00746DA8
    Corners seen_from(const Vector3& eye, float level);              // what a camera there sees at that depth, less that. @ 0x0035C260
    void forget_region_before();                                     // once all it sees is in the new one. @ 0x0035BF38, 0x0035BE1C

 private:
    enum Way : uint32_t { kUpAndDown = 1, kAcross = 2, kBoth = 3 };

    Vector2 push_in(Way way) const;                                  // @ 0x0035B0F8
    void move_corners(float x, float y);                             // inline in keep_inside
};

}  // namespace msr::game
