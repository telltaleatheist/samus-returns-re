// How the Morph Ball moves: it rolls. docs/movement.md, "The ball rolls".
#pragma once
#include <cstdint>

#include "game/world/input_component.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"

namespace msr::game {

// vtable 0x006D2208. Left out: the Spider Ball and its boost (+0x284 is 2 to 5), what holds the ball inside the queen (+0x4A8),
// sounds and effects. Most of the class's own functions branch by +0x284; what is here is the way of 1, that it rolls.
class CMorphBallMovement : public CPlayerMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x4EC;
    static CClass s_class;   // @ 0x00791458
    static void declare(Declare<CMorphBallMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CMorphBallMovement();                                            // @ 0x00343508
    ~CMorphBallMovement() override;                                  // @ 0x00343A1C
    void prepare() override;                                         // it hears its input part's actions. @ 0x0033D17C
    void begins_to_play(CEntity* before) override;                   // @ 0x0033D5AC
    void turned_on() override;                                       // @ 0x00343218
    void turned_off() override;                                      // @ 0x00337970
    void take_step(float delta) override;                            // @ 0x0033CCE4
    void stop(bool starts_action) override;                          // @ 0x00338AD4
    void ground_changed() override;                                  // @ 0x00340FD0
    void find_collider() override;                                   // @ 0x0033D1DC
    void keep_touch(const Touch& given) override;                    // @ 0x0033F73C
    void let_run(bool) override {}                                   // it writes +0x2E8, which nothing reads. @ 0x0033C15C
    void landed() override;                                          // @ 0x00343150
    void fall_ended() override;                                      // @ 0x0034006C
    bool touched(const Touch& touch, const MoveRound& round) override;                          // @ 0x00337A2C
    void round_done(const MoveRound& round) override;                                          // @ 0x00341EC8
    void done(const MoveOptions& options, const Motion& motion, MoveState& state) override;    // @ 0x00341AE0
    void thrown_by_bomb(const Vector3& from);                        // that lies there. @ 0x0033C760, with 0x005B23C0
    void thrown(const Vector3& by) override;                         // for a while the stick does nothing and nothing slows it. @ 0x0034093C
    void dies() override;                                            // it is Samus who does. @ 0x00342DF0
    void input_ends() override;                                      // @ 0x0033CC68
    void input_begins() override;                                    // @ 0x0033C170

    Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch* touch) override;   // @ 0x0033894C
    bool is_samus() const { return false; }                          // @ 0x005E569C
    bool is_ball() const { return true; }                            // @ 0x005E5694
    bool is_inside_queen() const { return false; }                   // what +0x4A8 leads to

    // +0x244 not kept, 4 bytes: the table of a listener to a collider, the Spider Ball's
    float running_x = 560;                           // +0x248, speeds
    float walking_x = 400;                           // +0x24C
    float spider_running_x = 350;                    // +0x250
    float spider_walking_x = 200;                    // +0x254
    float spider_impulse_x = 4000;                   // +0x258
    float air_running_x = 560;                       // +0x25C
    float air_walking_x = 400;                       // +0x260
    float jump_y = 1510;                             // +0x264
    float high_jump_y = 1740;                        // +0x268
    float fastest_down = -1800;                      // +0x26C, nothing reads it
    float fastest_up = 2085;                         // +0x270
    float late_jump = 0.1f;                          // +0x274, seconds after it left the ground
    float usual_rise = 2.5f;                         // +0x278, gravity's factor on the way up
    float hit_without_stick = 0.45f;                 // +0x27C, seconds
    float hit_without_friction = 0.45f;              // +0x280
    // +0x284 not kept, 4 bytes: the way it moves, and padding
    PlayerActionListener m_hears;                    // +0x288
    CInputComponent* m_heard = nullptr;              // +0x2AC, whom it hears; its movement itself there
    Vector3 m_way{0, 0, 0};                          // +0x2B0, what the stick asked for last
    float m_way_much = 0;                            // +0x2BC
    // +0x2C0 not kept, 41 bytes: a sound, and whether it may run
    bool jumps = false;                              // +0x2E9, by itself, until it is on the ground again. vtable +0x124: 0x0034320C
    bool holds_jump = false;                         // +0x2EA, since it jumped
    // +0x2EB not kept, 9 bytes: padding, and two numbers that stay 0
    float slides_seconds = 0;                        // +0x2F4, that are left in which nothing slows it, after a hit
    // +0x2F8 not kept, 4 bytes: the same for the stick, of the Spider Ball
    float friction = 6;                              // +0x2FC, the share of its speed that it loses in a second
    float no_stick_seconds = -1;                     // +0x300, that are left after a hit
    // +0x304 not kept, 2 bytes: the Spider Ball's boost
    bool loses_speed = true;                         // +0x306, when nothing asks it to go. Not after a bomb threw it, and then again
    bool loses_on_ground = false;                    // +0x307, once it lies on something
    bool loses_once_turned = false;                  // +0x308, or once the stick turns it round in the air
    // +0x309 not kept, 163 bytes: two lists of actions; where and when it jumped, and how far it came, which nothing of its own reads; the Spider Ball
    bool takes_stick = false;                        // +0x3AC, in the next step, however little it moved
    // +0x3AD not kept, 16 bytes: the same for the Spider Ball's button, the way along the floor, and that the stick was pushed to a side
    bool pushed_y = false;                           // +0x3BD, the stick was pushed up or down, and it wasn't taken yet
    // +0x3BE not kept, 2 bytes: padding
    Vector2 stick_taken{0, 0};                       // +0x3C0
    Vector2 stick_last{0, 0};                        // +0x3C8
    // +0x3D0 not kept, 12 bytes: the Spider Ball's
    float since_x = 0;                               // +0x3DC, seconds since the stick was pushed to a side
    float since_y = 0;                               // +0x3E0, or up or down
    // +0x3E4 not kept, 84 bytes: the way before, a touch and waits of the Spider Ball
    float spider_waits = 0.2f;                       // +0x438
    // +0x43C not kept, 8 bytes: the Spider Ball's
    StandsUp asks_for_samus = StandsUp::kNothing;    // +0x444
    float before_samus_seconds = 0;                  // +0x448, that must go by before it may
    // +0x44C not kept, 16 bytes: the Spider Ball's
    float oil_seconds = 0.25f;                       // +0x45C, at least
    // +0x460 not kept, 20 bytes: the Spider Ball's
    StringId moving_effect{"rolldust"};              // +0x474
    StringId oil_effect{"rolloil"};                  // +0x478
    StringId sliding_effect{"rolloilsliding"};       // +0x47C
    StringId change_material{"transformation"};      // +0x480
    StringId change_effect{"transformation_glow"};   // +0x484
    StringId impulse_effect{"impulse"};              // +0x488
    StringId fall_effect{"system/fx/generic/fall.bcptl"};                       // +0x48C
    StringId oil_fall_effect{"actors/characters/morphball/fx/oilimpact.bcptl"};   // +0x490
    // +0x494 not kept, 28 bytes: effects, and what holds it inside the queen
    StringId impulse_shake;                          // +0x4B0
    // +0x4B4 not kept, 8 bytes: the Spider Ball's
    uint32_t throws_since_ground = 0;                // +0x4BC, by bombs. It counts only while the player is slowed
    // +0x4C0 not kept, 16 bytes: the speed before a touch, which nothing reads
    bool rises_off_wall = false;                     // +0x4D0, as Samus did before: the stick does nothing
    // +0x4D1 not kept, 7 bytes: padding, and how long it doesn't rise, which nothing reads
    float falling_seconds = 0;                       // +0x4D8
    // +0x4DC not kept, 16 bytes: sounds, and what holds it inside the queen

 private:
    void begin_rolling();                                            // @ 0x0033B1D0, its case 1
    void lose_speed_again();                                         // a part of several
    void ask_for_nothing();                                          // @ 0x0033AE0C
    void find_ground_below();                                        // @ 0x0033C208
    void hear(float delta);                                          // @ 0x003395C4
    void hear_forced_stick();                                        // @ 0x002DD9CC
    // The way it is asked to go. vtable +0xC8. @ 0x0033E674
    void ask_to_go(const Vector3& way, const Vector3* look, float how_much);
    bool cannot_steer() const override { return CPlayerMovement::cannot_steer() || rises_off_wall; }   // @ 0x005B2314
    void roll(float delta);                                          // @ 0x0033B980
    void move_through_level(StepFrame& frame);                       // vtable +0x108. @ 0x0033D7C4
    bool find_ground_at(const MoveOptions& options, const MoveState& state, float below, Touch& found) const;
    void look_below(const MoveOptions& options, const MoveState& state);
    void fall_into_gap();                                            // @ 0x00342974
    void ask_to_stand_up();                                          // by the stick pushed up. A part of 0x0033EF2C
    void count(float delta);                                         // @ 0x0033C40C
    bool stands() const;                                             // @ 0x005AFC1C
    void go_faster(const Vector3& along, float delta);               // @ 0x003376E8
    void slow_down(const Vector3& along, float delta);               // @ 0x0033B0D4
    void add_its_gravity(const Vector3& along);                      // @ 0x00339420
    bool may_jump();                                                 // with the Spring Ball, from a floor that holds it. @ 0x00342FD0
    void jump();                                                     // vtable +0x128. @ 0x00342B48
    void jump_began();                                               // @ 0x00342E78
    Vector3 turned_by_rolling(const Vector3& angles, float to_x) const;   // @ 0x00340100
};

}  // namespace msr::game
