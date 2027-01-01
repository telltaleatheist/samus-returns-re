// How an entity moves: its speed, whether it is in the air, and the way it is asked to go. What takes the step is in the classes that
// derive from this one. docs/movement.md, "The classes".
#pragma once
#include <cstdint>

#include "game/collision/contact.h"
#include "game/math/matrix.h"
#include "game/world/component.h"

namespace msr::game {

struct ObjectPlace;

// vtable 0x006DC3D8
class CCharClassMovementComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x007916D4
    static void declare(Declare<CCharClassMovementComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float motion_speed = 0;            // +0x30, how much of its animation's own motion counts
    float friction = 0;                // +0x34, the share of its speed that is lost in a second
};

// vtable 0x006D238C. The original gives it no create function.
class CMovementComponent : public CComponent {
 public:
    static constexpr float kGravity = 2200.0f;       // from 0x00344124
    static constexpr float kSpeedUp = 0x1.0624dep-10f;   // 0.001: upward faster than that it is in the air. From 0x00344120
    static constexpr Vector3 kDown{0, -1, 0};        // in the class's record, +0x44
    static CClass s_class;   // @ 0x00799DEC
    static void declare(Declare<CMovementComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    void start() override;                                           // @ 0x00343C08
    void left(ScenarioEntities& from) override;                      // @ 0x00345168
    // The frame around the step: its own time, then what is added to its speed. @ 0x00345E24
    void step(float delta) override;
    void renew() override;                                           // @ 0x003445B8
    int32_t call(FunctionCall& given) override;                      // @ 0x003460C8

    void placed(const Vector3& place) override;
    void turned(const Vector3& angles) override;

    virtual void colliders_are_new() {}                              // vtable +0xEC, their layers. @ 0x003455F0
    virtual void air_changed() {}                                    // vtable +0x88, it left the ground or came to it. @ 0x00344694
    virtual bool falls() const;                                      // vtable +0x8C, gravity counts. @ 0x00344130
    virtual void add_gravity();                                      // vtable +0x90. @ 0x00344184
    virtual Vector3 down() const { return kDown; }                   // toward the ground, vtable +0xA4. @ 0x005B27F8
    virtual void take_step(float delta);                             // vtable +0xC4. @ 0x00344458
    virtual void stop(bool starts_action);                           // vtable +0xCC. @ 0x00344020
    virtual void ask_for(const Vector3* way, const Vector3* look, const float* how_much);   // vtable +0xD0. @ 0x00344EA8
    // The angles with which it looks that way, from those it has now, vtable +0xE4. @ 0x001EF53C
    virtual Vector3 looking_angles(const Vector3& now) const;
    static Vector3 angles_along(const Vector3& way);                 // @ 0x001EF544
    virtual void keep_ground(const Touch& touch) { ground = touch; }   // vtable +0xE0. @ 0x00344684

    virtual void keep_touch(const Touch& given);                     // vtable +0xDC. @ 0x003448D0
    virtual void start_over_from_here();                             // vtable +0xB0. @ 0x00343FD4
    bool goes_through_all() const;                                   // vtable +0x80. @ 0x0034440C
    virtual bool keeps_its_angles() const;                                 // vtable +0x94. @ 0x005B26D4
    virtual float motion_speed() const;                              // vtable +0xAC. @ 0x005B25E8
    bool is_flying() const;                                          // @ 0x005B2808
    void set_speed(const Vector3& to);                               // @ 0x00203F04
    // It is there after so long, whatever its action does. In 0x00302DFC, by 0x00345CA0 and 0x003455F4
    void push_to(const Vector3& to, float seconds);
    void leave_ground();                                             // inline at 0x0034454C
    void count_through_creatures(float delta);                       // @ 0x00344394
    bool goes_through_creatures() const;                             // @ 0x0034421C
    // Along the floor of that contact; to the right in the air or without one. @ 0x0034520C
    static Vector3 along_floor(bool in_air, const Touch& floor);
    void find_real_speed(float delta);                               // from where it was. @ 0x002CA688
    // How the action at play carries it in this step, and what is left of one that was cut short: the way as it is, the way along the floor, the
    // turn, and the side to which it looks after it. One whose AI says so goes the way asked for, too. @ 0x00344EFC
    void go_by_action(float delta, ObjectPlace& to, Vector3& raw, Vector3& carried, Matrix& turn, Vector3& new_look);

    // Not in this class: what only a player's or a character's is asked for, which those have: taking over from another entity's (+0x3C, 0x0032A1B0), events
    // (+0x74, 0x00344918), the ground's height (+0x98) and a place corrected by the model's height (+0x9C). Nor to be
    // asked to go a way (+0xC8, 0x003446C8): the navigations ask it (0x003A1F44, 0x003A203C, 0x0043081C, 0x00430BEC), of enemies, which have their own.

    bool was_asked = false;                          // +0x2D, to go some way, once; of an enemy alone here
    Vector3 way{1, 0, 0};                            // +0x30, the way asked for
    Vector3 last_way{1, 0, 0};                       // +0x3C, in the step before
    Vector3 look{1, 0, 0};                           // +0x48, the way it looks
    Vector3 last_look{1, 0, 0};                      // +0x54
    float how_much = 0;                              // +0x60, of the way
    float last_how_much = 0;                         // +0x64
    Vector3 origin{0, 0, 0};                         // +0x68, where it was before the step
    Vector3 origin_angles{0, 0, 0};                  // +0x74
    bool m80 = true;                                 // +0x80, not known
    bool in_air = false;                             // +0x81
    bool was_in_air = false;                         // +0x82
    float through_creatures_seconds = 0;             // +0x84, that are left of going through them
    float last_ground_height = 0;                    // +0x88, "LastValidZDepth"
    bool has_gravity = true;                         // +0x8C
    Vector3 real_speed{0, 0, 0};                     // +0x90, that it had in the last step
    float real_speed_length = 0;                     // +0x9C
    Touch kept_touch;                                // +0xA0
    Touch ground;                                    // +0xD8
    // +0x110 not kept, 12 bytes: not known
    bool through_creatures = false;                  // +0x11C, they don't stop it
    float farthest = 0;                              // +0x120, its class's +0xC0 for each interval of its own
    float gravity = kGravity;                        // +0x124
    Vector3 speed{0, 0, 0};                          // +0x128
    Vector3 more_speed{0, 0, 0};                     // +0x134, for one step
    bool through_all = false;                        // +0x140
    // +0x144 not kept, 4 bytes: its settings again (0x00345EFC); here settings_of_it
    float seconds_in_air = 0;                        // +0x148
    float seconds_on_ground = 0;                     // +0x14C
    Vector3 added{0, 0, 0};                          // +0x150, to its speed in each second, for one step
    // A push for a time, over what its action does: how far in a second, how much is left of the action's own way, and the seconds left.
    Vector3 push{0, 0, 0};                           // +0x15C
    Vector3 push_leaves{1, 1, 1};                    // +0x168
    float push_seconds = 0;                          // +0x174

    const CCharClassMovementComponent& settings_of_it() const;   // ours alone; the plain ones when its file's aren't ported

 private:
    void carry(float delta, ObjectPlace& to, const Matrix* motion, Vector3& raw, Vector3& carried);   // @ 0x00345384
    Vector3 project(const Vector3& along, const Vector3& moved) const;                         // @ 0x00345A24, 0x00345B2C
    void turn_by_action(ObjectPlace& to, const Matrix* kept, const Matrix* ahead, Matrix& turn, Vector3& new_look) const;   // @ 0x00345634
};

// Calls a function of its movement by name, with a number.
void tell_movement(CEntity& entity, const StringId& function, float value);

}  // namespace msr::game
