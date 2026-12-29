// Where Samus aims: up, down, ahead or on a slant, by the stick, her action and her gun. docs/movement.md, "Where she aims".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/actor_class.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/input_component.h"

namespace msr { class NamedValues; }

namespace msr::game {

class CGun;
class CSamusMovement;
struct HeldEffect;

// A direction of her aim. The animations of an action have these names; "Default" is for none.
enum Aim : uint8_t { kAimNone = 0, kAimUp = 1, kAimFrontUp = 2, kAimFront = 3, kAimFrontDown = 4, kAimDown = 5 };

// What her aim is doing. Locked: on a creature that she has just struck back.
enum class AimState : uint8_t { kUsual = 1, kFree = 2, kLocked = 3, kOff = 4, kNone = 5 };

// vtable 0x006D6E54
class CCharClassAimComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x64;
    static CClass s_class;   // @ 0x0077B818
    static void declare(Declare<CCharClassAimComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    // As the constructor leaves them, 0x003A431C; the defaults by name are others.
    float auto_aim_width = 30;                       // +0x30
    float auto_aim_length = 1500;                    // +0x34
    float auto_aim_cone_length = 210;                // +0x38
    float auto_aim_interp = 0x1.333334p-1f;          // +0x3C, 0.6
    float lock_on_interp = 3;                        // +0x40
    float lock_on_prediction = 0.5f;                 // +0x44, seconds
    float lock_after_dead = 0x1.51eb86p-1f;          // +0x48, seconds; 0.66
    float keeps_front = 1;                           // +0x4C, seconds
    float laser_goes_after = 0x1.99999ap-2f;         // +0x50, seconds after a shot; 0.4
    float analog_interp = 0x1.f6a7a4p+3f;            // +0x54, 5 pi
    float front_after_shot = 0x1.ccccccp-2f;         // +0x58, seconds; 0.45, as the next two
    float front_after_slant = 0x1.ccccccp-2f;        // +0x5C
    float front_after_second_gun = 0x1.ccccccp-2f;   // +0x60
};

// Of the free aim's angles.
struct AimStretch {
    float from = -1;   // +0x0
    float to = -1;     // +0x4
};

// What her aim goes to by itself, or is locked on, and by how much. @ 0x0029EFA0
struct AutoAim {
    static constexpr uint32_t k3dsSize = 0x98;
    float off = 0;                                   // +0x00, from where she would aim without it. While she is locked that is ahead
    float off_to = 0;                                // +0x04, where that goes
    float asked = 0;                                 // +0x08, the angle that comes of the stick and of it
    // +0x0C not kept, 12 bytes: the way before, which nothing reads
    Vector3 way{0, 0, 0};                            // +0x18, of the stick, one long
    Vector3 target_at{0, 0, 0};                      // +0x24, where what she aims at is
    // +0x30 not kept, 16 bytes: the middle and the name of its collider, which nothing is seen to read
    EntityHandle who;                                // +0x40, null too while she aims straight at one
    Vector3 from{0, 0, 0};                           // +0x44, her muzzle at that angle
    // +0x50 not kept, 24 bytes: the near corners of the cone
    Vector3 edges[2]{};                              // +0x68, its far ones, to either side of the way
    // +0x80 not kept, 24 bytes: those of the strip behind it
};

// vtable 0x006CC87C. docs/movement.md, "Where she aims", "She aims freely" and "She is locked on a creature", names what isn't ported.
class CAimComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x270;
    static CClass s_class;   // @ 0x0077B694
    static void declare(Declare<CAimComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CAimComponent();                                                 // @ 0x002A22B4
    ~CAimComponent() override;                                       // @ 0x002A273C

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x002A2284
    void prepare() override;                                         // hears her input part. @ 0x002A0678
    void renew() override;                                           // @ 0x002A2110
    void step(float delta) override;                                 // @ 0x002A21B4
    void happened(int16_t kind, NamedValues* arguments);             // in an action: 3, 111 or 179. vtable +0x74. @ 0x002A1138

    void forget();                                                   // vtable +0x60. @ 0x002A0B80, 0x002A2128
    // Her gun fires. While she aims freely she points where the stick does at once, not only bit by bit. @ 0x002A1858
    void about_to_fire(const CGun& gun);
    void gun_fired();                                                // @ 0x0029ECE8, through 0x002AA634
    void direct_shot(uint8_t aims, Vector3* direction) const;        // where a shot goes when her upper half aims there. @ 0x005A63F4

    void find_direction();                                           // in each step, and for an animation that is chosen. @ 0x002A127C
    void end_free(bool was_locked = false);                          // @ 0x0029F244
    // From now on she aims at that one, or, with null, at none. Another state comes at the next step. @ 0x002A1370, 0x002A181C
    // The camera draws near for a creature that wants it, with `with_camera`.
    void lock_on(CEntity* who, bool with_camera = false);
    void let_go_when_hurt();                                         // @ 0x002A1330
    // As she aims freely to behind her: she stands turned round at once, by an action of its own. False: not. @ 0x002A1A94
    bool turn_over();
    void turn_off(bool off);                                         // she doesn't aim, or again as the button for it says. @ 0x0029F0AC

    // In auto_aim.cpp. `fires`: by the stick as it is, not by m_smooth_x, and to what is near there at once. @ 0x005A7CE8
    float asked_angle(AutoAim& it, bool fires) const;
    void place_cone(float angle, AutoAim& it) const;                 // from her muzzle. @ 0x005A65C0
    // Whether there is one that a shot would be turned to now; without the stick, one straight ahead. 0x005A7CE8 as the laser asks it
    bool has_one_near() const;
    // In aim_laser.cpp. Also when a blow begins and when she becomes the ball. @ 0x0029EB80, 0x0029EB7C
    void hide_laser();

    AimState m_state = AimState::kUsual;             // +0x38, there a pointer to one of the four states, each with its number
    // +0x3C not kept, 40 bytes: the state before, and a list of the four
    AimState m_wanted = AimState::kNone;             // +0x64
    bool m_steps = false;                            // +0x68, a state's step runs: another state comes only after it
    // +0x69 not kept, 147 bytes: a flag that is never seen set, and the four states
    // +0xFC not kept, 4 bytes: the settings again
    float m_free_angle = 0;                          // +0x100, of the free aim: 0 is ahead, half pi up, one and a half down
    float m_side = 0;                                // +0x104, that she faces: half pi or less half pi
    AimStretch m_closed[2];                          // +0x108, angles where it doesn't stay: hanging, those at the wall. Below 0: none
    float m_closed_speed = 0x1.921fb6p+0f;           // +0x118, that it crosses one with, each second
    float m_free_speed = 0;                          // +0x11C, written only
    float m_laser_waits = 0;                         // +0x120, seconds
    PlayerActionListener m_hears;                    // +0x124, "AIM_INPUT"
    float m_x = 0;                                   // +0x14C, the stick: above 0 is ahead of her
    float m_y = 0;                                   // +0x150
    float m_length = 0;                              // +0x154
    float m_angle = 0;                               // +0x158, of it: 0 is ahead, above 0 is up
    float m_free_x = 0;                              // +0x15C, the free aim's, from -1 to 1
    float m_free_y = 0;                              // +0x160
    float m_smooth_x = 0;                            // +0x164, the same, following slowly
    float m_smooth_y = 0;                            // +0x168
    float m_last_x = 0;                              // +0x16C, those of the last step
    float m_last_y = 0;                              // +0x170
    uint8_t m_direction = kAimNone;                  // +0x174, an Aim
    float m_let_go_at = 0;                           // +0x178, the game's time when the free aim's button was let go
    bool m_holds = false;                            // +0x17C, that button is held
    float m_since_shot = -1;                         // +0x180, seconds; below 0: none counts
    float m_front_seconds = 0;                       // +0x184, that she still aims ahead
    bool m_lets_front_go = false;                    // +0x188, an action asks for it in this step
    StringId m_laser_effect;                         // +0x18C
    StringId m_auto_aim_effect;                      // +0x190
    StringId m_laser;                                // +0x194, the name of the one that shows, of those two; empty: it isn't found. There the effect itself
    // +0x198 not kept, 16 bytes: what hears the gun
    bool m_auto_aim = true;                          // +0x1A8
    float m_auto_aim_width = 0;                      // +0x1AC, now
    float m_auto_aim_cone_length = 0;                // +0x1B0
    AutoAim m_near;                                  // +0x1B4
    uint32_t m_laser_steps = 0;                      // +0x24C, since it last found one; whom it goes to is looked for in every third
    bool m_laser_finds = false;                      // +0x250, it goes to one that can be hit, or would with a shot
    bool m_takes_hold = false;                       // +0x251, it ends at what the Grapple Beam takes hold of from here
    EntityHandle m_locked_on;                        // +0x254
    float m_locked_for = 0;                          // +0x258, seconds
    int32_t m_shots = 0;                             // +0x25C, since then
    bool m_lock_on_sound = true;                     // +0x260
    float m_found_for = 0;                           // +0x264, seconds since m_laser_finds changed, while it does find one
    float m_since_found = 0;                         // +0x268, seconds since that was heard
    // +0x26C not kept, 4 bytes: the lock's

 private:
    const CCharClassAimComponent& settings_of_it() const;
    void hear_input(float delta);                                    // @ 0x0029ED48
    uint8_t direction() const;                                       // @ 0x005A7724
    uint8_t direction_by_stick(const CSamusMovement& movement) const;
    bool counts_as_front(const CSamusMovement& movement) const;

    // kNone: this one. `in`: as if it were that one; `anew`: it only begins. @ 0x005A72A8
    AimState wanted_state(AimState in, bool anew) const;
    bool may_lock() const;                                           // there is one to be locked on, alive or not dead for long. Inline there, twice
    AimState wanted_when_locked(bool anew) const;                    // the first half of it
    void ask_for_state();                                            // @ 0x002A2010
    void to_wanted();                                                // @ 0x006A6294
    void step_state(float delta);                                    // @ 0x006A6388
    void begin_free();                                               // @ 0x002A045C
    void step_free(float delta);                                     // @ 0x0029EC28
    float side_of_motion() const;                                    // 1 or -1, by an action's motion that was cut short. @ 0x0034598C
    void begin_locked(AimState before);                              // @ 0x002A0AB4
    void end_locked(AimState next);                                  // @ 0x002A0830
    void step_locked(float delta);                                   // @ 0x002A0944
    // Turns to it, at once with a `delta` below 0. `ahead`: to where one that flies soon is. @ 0x002A0D50
    void aim_at_locked(float delta, bool ahead);
    void place_ahead(CEntity& who);                                  // the last part of that
    float off_to_target(const AutoAim& it, float angle) const;       // from that angle on. @ 0x005A82F8
    static void turn_off(AutoAim& it, float delta, float speed);     // its off toward off_to. @ 0x005A7C48
    // In auto_aim.cpp.
    void find_near(float angle, AutoAim& it, bool fires) const;      // @ 0x005A68C8
    void let_go_of_near(float angle, AutoAim& it) const;             // a part of 0x005A7CE8
    float out_of_closed(float angle) const;                          // @ 0x005A7B7C
    bool stick_angle(float across, float up, AutoAim& it, float* angle) const;   // a part of 0x005A7CE8
    // In aim_laser.cpp.
    HeldEffect* laser() const;                                       // the one that shows, or null
    void step_laser(float delta);                                    // @ 0x0029F608
    void change_laser(const StringId& to);                           // on as the one before. In 0x002A0AB4 and 0x002A0830
    void turn_to(float angle, float delta);                          // @ 0x002A1C5C
    void look_by_stick(bool else_ahead) const;                       // inline in 0x002A1C5C and 0x0029F244
};

}  // namespace msr::game
