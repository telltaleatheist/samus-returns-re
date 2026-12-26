// How pieces fly off and fall: a speed, a weight, and turning. docs/freezing.md, "The pieces".
#pragma once
#include <cstdint>
#include <vector>

#include "game/world/movement.h"

namespace msr::game {

// vtable 0x006D4BC8
class CFakePhysicsMovement : public CMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x22C;
    static CClass s_class;   // @ 0x00799D60
    static void declare(Declare<CFakePhysicsMovement>& d);           // @ 0x00380FF4
    const CClass* get_class() const override { return &s_class; }

    CFakePhysicsMovement();                                          // @ 0x003811D0
    void renew() override;                                           // not what it derives from does. @ 0x00380F40
    void take_step(float delta) override;                            // @ 0x0038079C

    virtual bool is_at_rest();                                       // it met something too often: true, it stops. vtable +0xF8. @ 0x00380FF8
    // Whether it meets something in this step, where, and the way that points off it. This one only finds the angles along its way, and meets nothing.
    // vtable +0xFC. @ 0x00381008
    virtual bool meets(float delta, Vector3* at, Vector3* off);
    virtual void time_is_over();                                     // it is deleted. vtable +0x100. @ 0x003806C0

    // +0x178 not kept, 1 byte: 0, and nothing seen asks
    bool m_moves = true;                             // +0x179
    float m_waits_for = 0;                           // +0x17C, seconds until it moves
    std::vector<Vector3> m_forces;                   // +0x180, of this step; a chain there
    float m_time_factor = 1.0f;                      // +0x198, how fast its time goes
    Vector3 m_gravity{0, -1500, 0};                  // +0x19C
    bool m_falls = true;                             // +0x1A8
    float m_mass = 50.0f;                            // +0x1AC
    Vector3 m_speeds_up{0, -1500, 0};                // +0x1B0, by the forces
    Vector3 m_flies{0, 0, 0};                        // +0x1BC, its speed
    float m_fastest = -1.0f;                         // +0x1C8; below 0: as fast as it gets
    float m_presses = 0.5f;                          // +0x1CC, how much of its speed it is thrown back with
    int32_t m_most_meetings = 5;                     // +0x1D0
    int32_t m_meetings = 0;                          // +0x1D4, with a floor
    bool m_lies_down = true;                         // +0x1D8, after half of them it takes the angles below
    bool m_lies_x = true;                            // +0x1D9, which of them
    bool m_lies_y = true;                            // +0x1DA
    bool m_lies_z = true;                            // +0x1DB
    Vector3 m_lies{0, 0, 0};                         // +0x1DC
    bool m_turns_by_speed = false;                   // +0x1E8, the faster it flies the faster it turns
    Vector3 m_turns{0, 0, 0};                        // +0x1EC, in a second
    Vector3 m_way{0, 0, 0};                          // +0x1F8, in which it flies
    Vector3 m_along_way{0, 0, 0};                    // +0x204, the angles for it
    Vector3 m_along_way_turns{0, 0, 0};              // +0x210, in each step
    bool m_looks_along_way = false;                  // +0x21C
    bool m_bounces = true;                           // +0x21D
    float m_lasts = 0;                               // +0x220, seconds; 0: it stays
    float m_since_begun = 0;                         // +0x224
    // +0x228 not kept, 2 bytes: 0 and 7, and nothing seen asks

 private:
    void begin_anew();                               // @ 0x003806C8
    void bounce(float delta, const Vector3& at, const Vector3& off);   // in 0x0038079C
    void turn(float delta);                                            // the same
};

}  // namespace msr::game
