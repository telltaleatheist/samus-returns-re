// The controller METROID, which has the camera in play: it follows Samus or the ball, looks ahead where she faces and goes, and keeps to the level's regions.
// docs/scene.md, "How it follows Samus".
#pragma once
#include <cfloat>
#include <cstdint>

#include "game/camera/boundary_camera.h"

namespace msr::game {

class CEntity;
class CMorphBallMovement;

// vtable 0x006D1FD4
class CMetroidCameraCtrl : public CCameraBoundaryCtrl {
 public:
    static constexpr uint32_t k3dsSize = 0x1C4;
    static CClass s_class;   // @ 0x007912B4
    static void declare(Declare<CMetroidCameraCtrl>&) {}             // @ 0x00336DBC
    const CClass* get_class() const override { return &s_class; }

    CMetroidCameraCtrl() = default;                                  // @ 0x0033737C

    void begin(CameraObject& camera) override;                       // @ 0x00337250
    void end() override;                                             // @ 0x00337344
    void step(float delta) override;                                 // @ 0x0033715C
    void start_over() override;                                      // @ 0x003362B4
    void look_for() override;                                        // @ 0x00336430
    void come_nearer(float delta, bool jumps) override;              // @ 0x00336DF4
    void be_there() override;                                        // @ 0x00337128
    // It looks along z.
    Vector3 target_offset() const override { return {m_target_ends.hold(m_ahead.x), m_ahead.y, 0}; }          // @ 0x00336D88, 0x00336DB4
    Vector3 eye_offset() const override { return {m_eye_ends.hold(m_ahead.x), m_ahead.y, m_distance}; }       // @ 0x00336DC0, 0x00336DEC
    float lift() const override { return m_ahead.lift; }                   // @ 0x003370A0
    void take_lift(float to, float now) override { m_lift_room = to, m_ahead.lift = now; }          // @ 0x003370A8
    float most_lift() const override { return kMostLift; }           // @ 0x0033711C
    bool changes_region_fast() const override;                       // while the ball flies by the Spider Boost. @ 0x003370B4

    void jump_next() override { m_jumps_next = true; }               // @ 0x00337338

    // A level starts: in the next three steps it is where it wants to be, unless a second passes between two. @ 0x0014B090
    void follow_at_once();

    static constexpr float kMostLift = 280.0f;

    // +0x154 not kept, 24 bytes: where it wanted to stand and look before, written only
    // How far from the followed place it looks, and how much higher than the region lets it.
    struct Ahead {
        static constexpr uint32_t k3dsSize = 0xC;
        float x = 0;                         // +0x00
        float lift = 0;                      // +0x04
        float y = 0;                         // +0x08
    };
    Ahead m_ahead;                           // +0x16C, now
    Ahead m_wants_ahead;                     // +0x178, where that goes
    // Between which it looks ahead, across; the chase of the Diggernaut sets them.
    struct Ends {
        static constexpr uint32_t k3dsSize = 8;
        float least = -FLT_MAX;              // +0x00
        float most = FLT_MAX;                // +0x04
        float hold(float x) const { return x <= least ? least : !(x >= most) ? x : most; }
    };
    Ends m_target_ends;                      // +0x184
    Ends m_eye_ends;                         // +0x18C
    float m_lift_room = kMostLift;           // +0x194, the most that the region had room for
    float m_across_speed = 3.0f;             // +0x198, of m_ahead
    float m_wants_across_speed = 3.0f;       // +0x19C
    float m_up_speed = 20.0f;                // +0x1A0
    float m_wants_up_speed = 20.0f;          // +0x1A4
    float m_height_speed = 1.0f;             // +0x1A8, of the followed place
    float m_wants_height_speed = 1.0f;       // +0x1AC
    bool m_followed_flight = false;          // +0x1B0, the last time it looked: of the ball by the Spider Boost
    bool m_followed_ball = false;            // +0x1B1, the last time it looked
    int32_t m_steps_to_jump = 0;             // +0x1B4, in which it is at once where it wants to be if the region changes
    bool m_jumps_next = true;                // +0x1B8; so it does in the first step, and as a hold begins
    int32_t m_steps_at_once = 0;             // +0x1BC
    float m_last_at_once = 0;                // +0x1C0, on the clock

 private:
    float ahead_of(CEntity& samus, float faces, bool hangs) const;   // where she faces, across
    void look_ahead_of(const CMorphBallMovement& ball, float across, float up);   // in 0x00336430, from 0x00336A3C on
    void jump_there();
};

}  // namespace msr::game
