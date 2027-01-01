// How Samus moves on her feet and in the air: she falls, lands and stands. docs/movement.md, "Samus".
#pragma once
#include <cstdint>

#include "game/collision/collider.h"
#include "game/world/action_tags.h"
#include "game/world/input_component.h"
#include "game/world/player_movement.h"

namespace msr::game {

class CAimComponent;
class CAnimationComponent;
class CGrappleBeamComponent;
class CGrapplePointComponent;
class CGunComponent;
class CSamusGunComponent;
class CSamusMovement;
struct Block;
enum class AimState : uint8_t;

// The ways she can move, each an object with that number in the original. docs/movement.md, "Samus hangs from an edge", and docs/grapple-beam.md, "She pulls".
enum class MovesAs : uint32_t { kUsual = 1, kGrapples = 2, kHangs = 3, kDead = 4, kNone = 5 };

struct SamusWay {
    static constexpr uint32_t k3dsSize = 0x0C;
    SamusWay(CSamusMovement* whose, MovesAs number) : m_whose(whose), m_number(number) {}
    virtual ~SamusWay() = default;

    CSamusMovement* m_whose;                         // +0x04, there the machine that has them
    MovesAs m_number;                                // +0x08
};

// What she hangs from.
struct SamusHanging :                                // @ 0x003BBD34
    SamusWay,                                        // +0x00
    ColliderListener {                               // +0x0C
    static constexpr uint32_t k3dsSize = 0x58;

    explicit SamusHanging(CSamusMovement* whose) : SamusWay(whose, MovesAs::kHangs) {}
    void collider_changed(const Collider& which, bool only_layers) override;   // whether the edge is still there. Its other vtable's +0x00. @ 0x005E3B70

    Vector3 m_stand{0, 0, 0};                        // +0x10, where she stands after she climbed
    Vector3 m_edge{0, 0, 0};                         // +0x1C, as high as it, and her width beside it
    Vector3 m_away{0, 0, 0};                         // +0x28, from the wall
    Handle<Collider> m_on;                           // +0x34
    bool m_gone = false;                             // +0x38, the edge
    float m_seconds = 0;                             // +0x3C
    Vector2 m_held{0, 0};                            // +0x40, how the stick was when she took hold
    bool m_let_go_x = false;                         // +0x48, that it came back from there since
    bool m_let_go_y = false;                         // +0x49
    // +0x4A not kept, 2 bytes: padding
    Vector2 m_held_then{0, 0};                       // +0x4C, and how it was when she last stopped aiming freely
    bool m_let_go_x_then = false;                    // +0x54
    bool m_let_go_y_then = false;                    // +0x55
    bool m_aimed_freely = false;                     // +0x56, in the last step
};

// What it is that she does by what the Grapple Beam holds, each an object with that number in the original.
enum class GrapplesAs : uint32_t { kNone = 1, kSwings = 2, kHangs = 3, kPulls = 4 };
// And how far she is as she hangs from it.
enum class GrappleHang : uint32_t { kNone = 1, kGoes = 2, kThere = 3 };

// How fast she is drawn to a point.
struct GrapplePull {                                 // @ 0x003F83B4
    static constexpr uint32_t k3dsSize = 0x14;
    float m_added = 0;                               // +0x00, to her speed in a second, at most
    float m_friction = 0;                            // +0x04, of what of her speed is across the way; below 0: none of that is left
    float m_distance = 0;                            // +0x08, from the point, where she ends
    float m_arrives = 0;                             // +0x0C, seconds that the last of the way takes
    float m_most = 0;                                // +0x10, her speed
};

// How far below the point she swings, which the stick asks for up and down.
enum class SwingLength : uint32_t { kNone = 0, kShort = 1, kLong = 2 };
enum class SwingPush : uint32_t { kNone = 0, kPushes = 1, kBrakes = 2 };

// She swings from a point: on her way to below it first, and then at one of two lengths. Only at the long one the stick sideways gives her speed. docs/grapple-beam.md, "She swings".
// vtable 0x006DF844
struct GrappleSwing {                                // @ 0x0043EED0
    static constexpr uint32_t k3dsSize = 0x168;
    enum class State : uint32_t { kNone = 1, kGoes = 2, kThere = 3 };

    // +0x00 not kept, 20 bytes: what each way begins with, and the machine of these states
    State m_state = State::kNone;                    // +0x14, there a pointer to one of them
    // +0x18 not kept, 56 bytes: the rest of the machine, and the start of another
    bool m_swings = false;                           // +0x50, there a pointer to one of two states: 1 she hangs, or 2 swings with the stick
    // +0x54 not kept, 228 bytes: the rest of that machine, and the states
    bool m_may_push = true;                          // +0x138
    float m_push_side = 0;                           // +0x13C
    SwingPush m_push = SwingPush::kNone;             // +0x140
    float m_push_seconds = 0;                        // +0x144
    float m_push_waits = 0;                          // +0x148, seconds; never set
    SwingLength m_asked = SwingLength::kNone;        // +0x14C, by the stick
    SwingLength m_length = SwingLength::kNone;       // +0x150, stays from one time to the next
    bool m_stick_was_level = false;                  // +0x154, so that it may ask again
    float m_asked_seconds = 0;                       // +0x158
    float m_turns_to = 0;                            // +0x15C, a side, or 0
    bool m_has_hit = false;                          // +0x160, a wall: it ends
    bool m_waits = false;                            // +0x161, the next length does until the action lets her
    SwingLength m_next = SwingLength::kNone;         // +0x164
};

// By what the Grapple Beam holds.
// vtable 0x006DBC3C
struct SamusGrapple : SamusWay {                     // @ 0x003F8710
    static constexpr uint32_t k3dsSize = 0x39C;

    explicit SamusGrapple(CSamusMovement* whose) : SamusWay(whose, MovesAs::kGrapples) {}

    // +0x0C not kept, 8 bytes: the machine of the four ways to do it
    GrapplesAs m_as = GrapplesAs::kNone;             // +0x14, there a pointer to one of them
    // +0x18 not kept, 60 bytes: a list of them, and the first
    GrappleSwing m_swing;                            // +0x54
    // +0x1BC not kept, 20 bytes: what each of them begins with
    // The third, she hangs, vtable 0x006DF3C0.
    GrappleHang m_hang = GrappleHang::kNone;         // +0x1D0, there a pointer to one of its three states
    Vector3 m_hangs_at{0, 0, 0};                     // +0x270
    // The fourth, she pulls, vtable 0x006DF404: her feet are on the ground and she does. In the air she doesn't, and nothing pulls.
    bool m_pulls = false;                            // +0x290, there a pointer to one of its three states
    bool m_has_finished = false;                     // +0x2C4, it came off
    int32_t m_stage = 0;                             // +0x2C8, what the action's "PullStage" said last
    ObjectRef m_point;                               // +0x338
    Matrix m_turn = scale_matrix(1, 1, 1);           // +0x33C, that she has to do while she is drawn, bit by bit
    float m_turn_seconds = 0;                        // +0x37C, for all of it
    float m_turn_left = 0;                           // +0x380
    GrapplePull m_draws;                             // +0x384
    // +0x398 not kept, 4 bytes: the step's frame, which is handed on
};

// vtable 0x006CDC74. What is left out of it is named in docs/movement.md.
class CSamusMovement : public CPlayerMovement {
 public:
    static constexpr uint32_t k3dsSize = 0xBE4;
    static CClass s_class;   // @ 0x00791CE4
    static void declare(Declare<CSamusMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CSamusMovement();                                                // @ 0x002CCC88
    ~CSamusMovement() override;                                      // @ 0x002CD158
    void prepare() override;                                         // she hears her input part's actions. @ 0x002C6BBC
    void start() override;                                           // @ 0x002C4294
    void begins_to_play(CEntity* before) override;                   // @ 0x002C7140
    void stops_playing(CEntity* next) override;                      // the ball doesn't hang. @ 0x002C83D8
    void take_step(float delta) override;                            // @ 0x002C6478
    void stop(bool starts_action) override;                          // @ 0x002C4E7C
    void air_changed() override;                                     // @ 0x002C7110
    void stand_at(const Vector3& place) override;                    // she doesn't fall then. @ 0x002C5660
    void ground_changed() override;                                  // in the air she has a shorter collider. @ 0x002CA39C
    ActionAsked fall_end() const override;                           // she runs on, or she spun. @ 0x002CA3FC
    void fall_ended() override;                                      // @ 0x002C8E48
    void let_run(bool on) override { may_run = on; }                 // @ 0x002C5704
    bool is_jumping() const override;                                // @ 0x002CCBCC
    void choose_hittable() override;                                 // @ 0x002CA9B4
    Collider* harmed_collider() override;                            // none while the Grapple Beam draws her to where she will hang. @ 0x005AA458
    void colliders_are_new() override { m_hit_at = StringId(); }     // @ 0x002CA38C
    void turned_on() override;                                       // @ 0x002CCC40
    void lives_again() override { ask_for(MovesAs::kUsual); }        // @ 0x002CC600
    void dies() override;                                            // @ 0x002CC310
    void landed() override;                                          // @ 0x002CC62C
    void input_ends() override;                                      // @ 0x002C5E10
    void input_begins() override;                                    // @ 0x002C5A1C
    // The mover's, once for each contact, once for each round and at the end of a move.
    bool touched(const Touch& touch, const MoveRound& round) override;   // @ 0x002C42C4, 0x002C9384
    void round_done(const MoveRound& round) override;                    // @ 0x002CAD18, 0x002CAD70
    void done(const MoveOptions&, const Motion& motion, MoveState& state) override;   // blocks break under her. @ 0x002CA924, 0x002CA028

    bool stands_up_by_stick() const;                                 // since a moment ago: up is for that, not for aiming. @ 0x005A9E4C
    bool is_samus() const { return true; }                           // @ 0x005E5694
    bool is_ball() const { return false; }                           // @ 0x005E569C
    bool is_blocked_at(const Vector3& place, uint16_t layers, Shape* shape) const;   // null: her own. @ 0x005AFB00
    // The Grapple Beam in her hand lets go of what it holds, and is gone at once or comes back. For scripts "ForceDetachGrapple". @ 0x002C8394, 0x002C832C, 0x002C753C
    void let_go_of_grapple(bool at_once);
    void left(ScenarioEntities& from) override;                      // the same. @ 0x003450F8

    float running_jump_x = 560;                      // +0x244, speeds
    float jump_y = 1700;                             // +0x248
    float high_jump_y = 2085;                        // +0x24C
    float fastest_down = -1800;                      // +0x250
    float fastest_up = 2085;                         // +0x254
    float air_brake = 0.5f;                          // +0x258
    float late_jump = 0.1f;                          // +0x25C, seconds after she left the ground
    float usual_rise = 2.5f;                         // +0x260, gravity's factor on the way up
    float rise = 0;                                  // +0x264, the factor now
    float other_rise = 1;                            // +0x268, the one it goes to for a time
    float other_rise_seconds = -1;                   // +0x26C, that are left of it
    float to_other_rise = -1;                        // +0x270, how fast it goes there; below 0: at once
    float to_usual_rise = -1;                        // +0x274, and back
    float aim_up_delay = 0.33f;                      // +0x278
    float hang_climb_delay = 0.3f;                   // +0x27C
    float running_fall_x = 750;                      // +0x280
    float spin_abort = 0.1f;                         // +0x284
    float space_jump_delay = 0.4f;                   // +0x288
    float spin_x = 600;                              // +0x28C
    float air_run_x = 400;                           // +0x290
    float air_walk_x = 300;                          // +0x294
    PlayerActionListener m_hears;                    // +0x298
    bool hears_nothing = false;                      // +0x2C0
    bool may_run = true;                             // +0x2C1
    // +0x2C2 not kept, 1 byte: the other button's in a spin
    bool holds_jump = false;                         // +0x2C3, in this step
    float since_spin = 0;                            // +0x2C4, seconds, or since the last Space Jump
    float spin_seconds = 0;                          // +0x2C8
    float space_jump_seconds = 0;                    // +0x2CC, spinning since she did one
    float grapple_seconds = 0;                       // +0x2D0
    bool pushes_down_anew = false;                   // +0x2D4, the stick, in this step, and hardly to a side
    float lets_go_seconds = 0;                       // +0x2D8, that are left in which she takes hold of nothing
    float held_side_seconds = 0;                     // +0x2DC, that are left in which she neither turns round nor runs to the other side
    bool keeps_look = false;                         // +0x2E0, nor looks another way while that lasts
    // +0x2E4 not kept, 4 bytes: set to 0 and never read
    bool jumps_off_wall = false;                     // +0x2E8, she still rises from one, and the stick does nothing
    bool turned_by_wall = false;                     // +0x2E9, and turned: she keeps her angles, whatever way she looks
    float falling_seconds = 0;                       // +0x2EC
    float not_rising_seconds = 0;                    // +0x2F0
    float spin_held_seconds = 0;                     // +0x2F4, a spin with her gun's +0xC8 set
    float kept_side = 0;                             // +0x2F8, where a steep wall is that she touched in the air: the stick doesn't push her there
    float kept_side_seconds = 0;                     // +0x2FC, that are left of it
    float relaxed_seconds = 0;                       // +0x300, no way was asked for
    bool pushed_to_crouch = false;                   // +0x304, she crouched by this push down
    bool down_is_used = true;                        // +0x305, this push down doesn't make her crouch
    bool stands_up = false;                          // +0x306, by this push up
    bool up_is_used = true;                          // +0x307, this push up doesn't make her stand up
    float standing_up_seconds = 0;                   // +0x308
    bool m_turns_back = false;                       // +0x30C, the action that turns her was for the other side than the stick is now
    bool at_wall = false;                            // +0x30D, a press jumps off it
    float at_wall_seconds = 0;                       // +0x310
    Vector3 at_wall_angles{0, 0, 0};                 // +0x314, hers there
    // +0x320 not kept, 4 bytes: not known
    int32_t space_jumps = 0;                         // +0x324, in this spin
    // +0x328 not kept, 24 bytes: what the aim needs
    StringId m_hit_at;                               // +0x340, the name of her collider that can be hit now
    // +0x344 not kept, 12 bytes: what the stick and jumps need
    Touch m_wall;                                    // +0x350, beside her, touched in the last step
    StringId oil_effect{"actors/characters/morphball/fx/oilimpact.bcptl"};   // +0x388
    Touch m_oil;                                     // +0x38C, the last with oil beside her in a spin
    bool finds_oil = false;                          // +0x3C4, and no press has slipped on it yet
    uint32_t m_touched_count = 0;                    // +0x3C8
    Touch m_touched[16];                             // +0x3CC, in all rounds of this move
    // +0x74C not kept, 8 bytes: the start of the machine that has her states
    MovesAs m_moves_as = MovesAs::kUsual;            // +0x754, there a pointer to one of them
    // +0x758 not kept, 40 bytes: the one before, and a list of them
    MovesAs m_wanted = MovesAs::kNone;               // +0x780, the next one
    bool m_steps_as = false;                         // +0x784, one of them steps now, so the next one waits
    // +0x785 not kept, 15 bytes: a flag with which the next one waits outside of a step too, always set but in stops_playing (from 0x002C6F20 on), and the first one
    SamusGrapple m_grapple{this};                    // +0x794
    SamusHanging m_hanging{this};                    // +0xB30
    // +0xB88 not kept, 12 bytes: the last
    float jumped_at_y = 0;                           // +0xB94
    float highest = 0;                               // +0xB98, above that
    float jumped_at_x = 0;                           // +0xB9C
    float farthest_aside = 0;                        // +0xBA0
    int32_t pushes_down = 0;                         // +0xBA4, one after the other
    // +0xBA8 not kept, 4 bytes: written only
    bool stick_let_go = true;                        // +0xBAC, since the last of them
    float pushes_within = 0.4f;                      // +0xBB0, seconds for the second one
    float push_seconds = 0.4f;                       // +0xBB4, since the first
    bool asks_for_ball = false;                      // +0xBB8, by the second
    float since_ball_seconds = 0;                    // +0xBBC, that are left in which she doesn't become the ball again
    bool m_at_low_edge = false;                      // +0xBC0, found in the last step's move
    Vector3 m_low_edge_from{0, 0, 0};                // +0xBC4, where "borderup" begins
    Vector3 m_low_edge_look{0, 0, 0};                // +0xBD0, how she looked then
    // +0xBDC not kept, 8 bytes: what is below

    Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch* touch) override;   // @ 0x002C4920

    // False when no action starts for it. @ 0x002C571C
    bool start_turn(bool forced);
    void lower_gun();                                                // an action's event 182. A part of 0x002C86B4
    void hold_side(NamedValues& arguments);                          // and 76, as a drag ends. The same
    void happened(int16_t kind);                                     // its events 4, 19, 161 and 169. @ 0x003BAE5C, a part of 0x002C86B4
    void step_state(StepFrame& frame);                               // @ 0x006A9D88
    float gravity_of_action() const;                                 // @ 0x005A9F44
    bool hangs_by_grapple() const { return m_grapple.m_as == GrapplesAs::kHangs; }   // or is on her way. @ 0x005AA4B8
    bool swings_by_grapple() const { return m_grapple.m_as == GrapplesAs::kSwings; }   // the same. @ 0x005AA4D8
    static bool stops_in_flight(const Vector3& normal);              // what is touched as she is drawn to a point: not what is level or upright. @ 0x00435A48
    void pull_event(NamedValues& arguments);                         // and 42, as she pulls. @ 0x00436B24
    const Vector3& hangs_at() const { return m_hanging.m_edge; }     // @ 0x001EB978

    // samus_hanging.cpp: an edge that she touches in the air, low enough to step up onto by an action of its own.
    bool find_low_edge(const MoveState& state);                      // @ 0x002C8EF4
    bool step_up(StepFrame& frame);                                  // in the step after. @ 0x0036E3D4

 private:
    const CAimComponent* aim() const;
    const CGunComponent* gun() const;
    const CSamusGunComponent* own_gun() const;                       // which breaks blocks, or null
    AimState aim_state() const;
    bool aims_freely_or_locked() const;
    void begin_ball(CAnimationComponent& its, const StringId& name, uint32_t flags, float seconds = -1.0f, bool lowers_gun = true) const;   // @ 0x002CA734
    void act_while_charging();                                       // inline in 0x002C6478
    void end_spin_by_gun(float delta);                               // @ 0x002C8230
    void ask_by_input();                                             // @ 0x002C50B8
    bool has(const StringId& item) const;                            // of her inventory, 0x00186F58
    void count_pushes_down(const StickNow& now);                     // the end of 0x002C50B8, from 0x002C5568
    void crouch_or_ball();                                           // @ 0x002C984C
    void stand_up();                                                 // or run, from crouching. @ 0x002C6C1C
    void jump();                                                     // vtable +0x128. @ 0x002CB7B0
    void jump_began();                                               // @ 0x002CC388
    void count_jump(float delta);                                    // @ 0x002C5A64
    void steer_in_air();                                             // @ 0x002C8418
    void look_for_wall(float delta);                                 // to jump off. @ 0x002C5E70
    void slip_on_oil();                                              // a press beside a wall with oil: seen and heard, but no jump. A part of 0x002CB7B0, with 0x005A9C7C
    void leave_wall();
    void jump_off_wall(float up, float across);                      // 0x002CBA24 to 0x002CBBB4
    bool keeps_its_angles() const override { return CPlayerMovement::keeps_its_angles() || turned_by_wall; }   // @ 0x005AA020
    bool cannot_steer() const override { return jumps_off_wall || CPlayerMovement::cannot_steer(); }   // @ 0x005AA430
    // The way she is asked to go. An action may keep her looking where she does. vtable +0xC8. @ 0x002C7A18
    void ask_to_go(const Vector3& way, const Vector3* look, float how_much);
    void turn_round();                                               // @ 0x002C4AD4
    void relax_or_run();                                             // @ 0x002C89AC
    // In the air she plays "fall", or what her action names for it, and after a jump "jump2fall" once she goes down. Her usual state's, whose
    // table (0x006D4360) has it at +0x18; the hanging one has nothing there. @ 0x0036E7F4
    void fall_in_air();
    void find_rise(float delta);                                     // @ 0x002CA810
    void add_her_gravity(const Vector3& along);                      // @ 0x002C4F0C
    void slow_in_air(float delta);                                   // @ 0x002C6E24
    // How fast she loses speed to the sides in the air, and the speed she keeps.
    struct AirFriction {
        float slows = 10, keeps = 0;
    };
    AirFriction air_friction() const;                                // @ 0x005AA040
    void move_through_level(StepFrame& frame);                       // vtable +0x108. @ 0x002C718C
    bool slip_off();                                                 // into a gap. @ 0x002C9DC0

    // samus_grapple.cpp
    CGrappleBeamComponent* grapple_beam() const;                     // of the gun in her hand, or null
    CGrapplePointComponent* grapple_point() const;                   // the one that this began with, or null. @ 0x003F6EA4
    bool grapples_now() const;                                       // the beam holds what she can hang from or pull. The start of 0x0036E160
    void begin_grapple(StepFrame* frame);                            // @ 0x003F8520, 0x00436AC4
    void step_grapple(StepFrame& frame);                             // @ 0x003F8484, 0x0034BC30
    void leave_grapple();                                            // from outside, or as it is over. @ 0x003F683C, 0x003F83C4, 0x003F6920
    void end_pull();                                                 // @ 0x0029F064, 0x00436CE4
    void finish_grapple(StepFrame& frame);                           // @ 0x0034B518, 0x0034B740, 0x0034B690
    void relax_from_grapple(StepFrame& frame);                       // she let go before it came off. @ 0x0034B81C
    void begin_hanging_by_grapple(StepFrame* frame);                 // @ 0x00435DB0, 0x00436454
    void step_hanging_by_grapple(StepFrame& frame);                  // @ 0x00436120, 0x004362BC, 0x00435AC4
    void hang_there();                                               // she is there. @ 0x00435B74
    void end_flight();                                               // @ 0x002AB168
    void be_still();                                                 // no speed, and none that is added
    void draw_to(StepFrame& frame, const GrapplePull& how, bool leans = false);   // nearer to the point; and her head toward it. @ 0x003F72A8
    void play_from_here(const char* name, const Vector3& to);        // already turned about y to where she ends, so that only the rest is left for the action
    void reach_for_point(const char* name, StepFrame* frame, bool turns);   // an action on the way to it. @ 0x003F6998
    bool play_turning(const char* name, float seconds, const Matrix& now, const Vector3& to);   // below 0: for as long as the action takes. @ 0x003F6EC4
    bool turn_on(StepFrame& frame);                                  // a step of that turn, or false. @ 0x003F6DBC
    void begin_pulling();                                            // @ 0x00436FE8
    void step_pulling(StepFrame& frame);                             // @ 0x00436D00
    float pull_way(const CGrapplePointComponent& point, float* angle, float* across) const;   // how much the stick is pushed toward it. A part of both
    void play_pull(float pushed, const Vector3& from, float turned, const Vector3& there, bool begins);   // @ 0x00437334

    // samus_swing.cpp
    struct SwingStick {
        SwingLength to = SwingLength::kNone;         // +0x00
        float x = 0;                                 // +0x04
    };
    // How she is under the point.
    struct SwingNow {
        Vector3 way{0, 0, 0};                        // +0x00, to the point, without its depth
        float far = 0;                               // +0x0C
        // +0x10 not kept, 12 bytes: the way, one long
        Vector3 beside{0, 0, 0};                     // +0x1C, to the right as she is below it
        Vector3 speed{0, 0, 0};                      // +0x28
        // +0x34 not kept, 4 bytes: how much of it goes to the point
        float across = 0;                            // +0x38, and to that side
        Vector3 faces{0, 0, 0};                      // +0x3C
        bool is_slow = false;                        // +0x48
        bool is_below = false;                       // +0x49
        // +0x4C not kept, 4 bytes: the side that she goes to, or is pushed to
    };
    void begin_swing(StepFrame* frame);                              // @ 0x0043D458, 0x0043E4C4
    void step_swing(StepFrame& frame);                               // @ 0x0043D784, 0x0043E250, 0x0043CC58
    void swing_there();                                              // @ 0x0043CE10
    // Each says whether the other one takes its turn now.
    bool step_still(const SwingStick& stick, SwingLength asked, const SwingNow& now, float delta);     // @ 0x0043D590
    bool step_swinging(const SwingStick& stick, SwingLength asked, const SwingNow& now, float delta);   // @ 0x0043D9BC
    void play_swing(const SwingStick& stick, const SwingNow& now, bool brakes);                        // what goes with it. A part of that
    void play_named_by_action(const char* argument, const char* otherwise, float seconds);              // by the tag "Grapple" of the one at play. A part of both 0x0043D818 and 0x0043D9BC
    void jump_off_swing(StepFrame& frame);                           // or she only lets go. @ 0x0043D0E8
    SwingStick swing_stick() const;                                  // @ 0x0043D07C
    SwingNow swing_now() const;                                      // @ 0x005CA294
    GrapplePull how_to_swing(SwingLength stick, bool goes) const;    // on her way there, or there. @ 0x0043EE04
    bool may_swing() const;                                          // nothing below the point that she would meet. @ 0x0043E8C0
    bool push_goes_on(float x, const SwingNow& now, float delta);    // @ 0x0043DF0C
    void begin_push(float side);                                     // @ 0x0043D818
    void push_swing(const SwingNow& now, float delta);               // @ 0x0043EA54
    void turn_in_swing(StepFrame& frame);                            // @ 0x0043E77C
    Matrix turn_to_side(float side, StepFrame& frame) const;         // about y, so far as it comes in a step. @ 0x0043EC88
    bool may_spin() const;                                           // a jump. @ 0x005A9BB0

    // samus_hanging.cpp
    friend struct SamusHanging;
    // An edge near a point, on the side of `way`: a level top and an upright wall, and room beside it.
    struct Edge {
        Vector3 at{0, 0, 0};                         // as high as the top, her width beside the wall
        Vector3 place{0, 0, 0};                      // the same place beside the wall, as high as the point
        Touch wall;
    };
    bool find_edge(const Vector3& point, const Vector3& way, Edge* edge) const;   // @ 0x002C4338
    bool take_hold(StepFrame& frame);                                // @ 0x0036EAE8
    void step_usual(StepFrame& frame);                               // @ 0x0036E160
    bool may_step_up() const;                                        // @ 0x005A9B0C, inline in 0x002CAD70
    void step_hanging(StepFrame& frame);                             // @ 0x003BB73C
    void ask_for(MovesAs next);                                      // in her next step, or after this one. The end of 0x002CC310 and 0x002CC600
    void change_state(StepFrame* frame = nullptr);                   // @ 0x006A9C94
    void begin_hanging();                                            // @ 0x003BBB80
    void end_hanging();                                              // @ 0x003BB700, 0x003BAEF8
    enum class Answer : uint8_t { kUsual, kJumped, kNothing };
    void raise_gun_hanging(CAnimationComponent& its);                // from 0x003BB904 on
    void hear_stick_hanging();                                       // @ 0x003BABD4
    bool may_climb() const;                                          // @ 0x003BBCA4
    bool climb(StepFrame& frame);                                    // up to the edge, if there is room. @ 0x003BB4A8
    bool has_room_after(const StringId& action, Shape* shape, uint16_t layers, const Vector3& from, Vector3* there) const;   // @ 0x005AA1E0
    enum class Gap : uint8_t { kNone, kOneUp, kTwoUp };
    bool stands_at_wall();                                           // on the side that she is asked to go to. The first half of 0x002C7B54
    Gap find_gap();                                                  // with room for the ball alone, one or two blocks up. @ 0x002C7B54
    Answer jump_from_edge();                                         // off it, or she lets go. @ 0x003BB024
    bool is_past_edge(const Touch& touch, const MoveRound& round, const Vector2& middle, const Vector2& half) const;   // @ 0x002DE15C
    bool stand_up(const Touch& found, const MoveRound& round, Collider& usual, float taller);   // inline at 0x002CB08C
};

}  // namespace msr::game
