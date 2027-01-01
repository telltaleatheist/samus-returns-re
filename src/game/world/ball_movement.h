// How the Morph Ball moves: it rolls, and as the Spider Ball it holds on to walls and ceilings. docs/movement.md, "The ball rolls" and "The Spider Ball".
#pragma once
#include <cstdint>
#include <vector>

#include "game/collision/collider.h"
#include "game/collision/edges.h"
#include "game/world/input_component.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"

namespace msr::game {

class FirstTouch;

// How the ball goes about now, +0x284.
enum class BallWay : uint8_t { kRolls = 1, kHolds = 2, kFlies = 3, kSlides = 4, kRidesAlong = 5 };   // on a surface; by the Spider Boost; on oil; on something round that turns

// vtable 0x006D2208.
// What only the Spider Ball does is in spider_ball.cpp and spider_boost.cpp, and how it is inside the Queen in ball_inside.cpp.
class CMorphBallMovement : public CPlayerMovement,   // +0x000
                           public ColliderListener { // +0x244, to what the Spider Ball is on
 public:
    static constexpr uint32_t k3dsSize = 0x4EC;
    static CClass s_class;   // @ 0x00791458
    static void declare(Declare<CMorphBallMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    CMorphBallMovement();                                            // @ 0x00343508
    ~CMorphBallMovement() override;                                  // @ 0x00343A1C
    void prepare() override;                                         // it hears its input part's actions. @ 0x0033D17C
    void begins_to_play(CEntity* before) override;                   // @ 0x0033D5AC
    void stops_playing(CEntity* next) override;                      // @ 0x0033F3E0
    void turned_on() override;                                       // @ 0x00343218
    void turned_off() override;                                      // @ 0x00337970
    void take_step(float delta) override;                            // @ 0x0033CCE4
    void stop(bool starts_action) override;                          // @ 0x00338AD4
    void air_changed() override;                                     // @ 0x0033D55C, with 0x00340478
    void ground_changed() override;                                  // @ 0x00340FD0
    void stand_at(const Vector3& place) override;                    // it has landed then. @ 0x0033C0CC
    void find_collider() override;                                   // @ 0x0033D1DC
    void keep_touch(const Touch& given) override;                    // @ 0x0033F73C
    void let_run(bool) override {}                                   // it writes +0x2E8, which nothing reads. @ 0x0033C15C
    bool is_jumping() const override { return jumps; }               // @ 0x0034320C
    void landed() override;                                          // @ 0x00343150
    void fall_ended() override;                                      // @ 0x0034006C
    bool touched(const Touch& touch, const MoveRound& round) override;                          // @ 0x00337A2C
    void round_done(const MoveRound& round) override;                                          // @ 0x00341EC8
    void done(const MoveOptions& options, const Motion& motion, MoveState& state) override;    // @ 0x00341AE0
    void thrown_by_bomb(const Vector3& from);                        // that lies there. @ 0x0033C760, with 0x005B23C0
    void thrown(const Vector3& way, const CEntity* by) override;     // for a while the stick does nothing and nothing slows it. @ 0x0034093C
    void dies() override;                                            // it is Samus who does. @ 0x00342DF0
    void input_ends() override;                                      // @ 0x0033CC68
    void input_begins() override;                                    // @ 0x0033C170
    void collider_changed(const Collider& which, bool only_layers) override;   // @ 0x0033D3F8
    void level_changed() override;                                   // @ 0x00343180
    void start_over_from_here() override;                            // put somewhere else, it holds on no longer. @ 0x00338AA0

    Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch* touch) override;   // @ 0x0033894C
    bool is_samus() const { return false; }                          // @ 0x005E569C
    bool is_ball() const { return true; }                            // @ 0x005E5694
    bool is_inside_queen() const { return m_inside.get(); }          // @ 0x005E58B0
    void hold_inside(CEntity* whose);                                // her, from now on; null: she lets go. @ 0x00306D4C
    void begin_boost();                                              // the Spider Boost: off what it holds on to, straight away from it. @ 0x0033FFEC
    void taken_hold_of() { move_as(BallWay::kRolls, Looks::kFlashes); }   // the Spider Ball lets go
    void use_collider_of_held(bool held);                            // a taller one, or its own again. In 0x001437CC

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
    BallWay moves_as = BallWay::kRolls;              // +0x284
    PlayerActionListener m_hears;                    // +0x288
    Vector3 m_way{0, 0, 0};                          // +0x2B0, what the stick asked for last
    float m_way_much = 0;                            // +0x2BC
    // What is heard as it rolls, by the way it goes, each a handle in the original.
    uint32_t m_rolls_sound = 0;                      // +0x2C0
    uint32_t m_spider_sound = 0;                     // +0x2C8
    uint32_t m_boost_sound = 0;                      // +0x2D0
    uint32_t m_oil_sound = 0;                        // +0x2D8
    uint32_t m_oil_back_sound = 0;                   // +0x2E0
    // +0x2E8 not kept, 1 byte: whether it may run
    bool jumps = false;                              // +0x2E9, by itself, until it is on the ground again
    bool holds_jump = false;                         // +0x2EA, since it jumped
    // +0x2EB not kept, 9 bytes: padding, and two numbers that stay 0
    float slides_seconds = 0;                        // +0x2F4, that are left in which nothing slows it, after a hit
    // +0x2F8 not kept, 4 bytes: the same for the stick, of the Spider Ball
    float friction = 6;                              // +0x2FC, the share of its speed that it loses in a second
    float no_stick_seconds = -1;                     // +0x300, that are left after a hit
    bool jumped_off = false;                         // +0x304, a wall or a ceiling: it takes the stick anew as it lands
    bool stops_once_it_holds = false;                // +0x305
    bool loses_speed = true;                         // +0x306, when nothing asks it to go. Not after a bomb threw it, and then again
    bool loses_on_ground = false;                    // +0x307, once it lies on something
    bool loses_once_turned = false;                  // +0x308, or once the stick turns it round in the air
    // +0x309 not kept, 75 bytes: two lists of actions; where and when it jumped, and how far it came, which nothing of its own reads
    // The outline that the Spider Ball is on: the edge under it, and the next one the way it goes. Places are the level's.
    const PolygonsShape* m_polygons = nullptr;       // +0x354
    const Polygon* m_polygon = nullptr;              // +0x358
    uint32_t m_edge = kNoEdge;                       // +0x35C, the corner it begins at
    uint32_t m_next_edge = kNoEdge;                  // +0x360
    plane::Edge m_on{};                              // +0x364
    plane::Edge m_next{};                            // +0x374
    Vector3 m_next_normal{0, 0, 0};                  // +0x384
    Vector3 m_normal{0, 0, 0};                       // +0x390, away from the edge
    uint32_t m_made_of = 0;                          // +0x39C, Polygon::Corner::m_surface
    uint32_t m_next_made_of = 0;                     // +0x3A0
    bool m_goes_forward = false;                     // +0x3A4, from the edge's first corner to its second
    float spider_flattest = 1;                       // +0x3A8, in place of the -0.3 of who stands: any direction is ground
    bool takes_stick = false;                        // +0x3AC, in the next step, however little it moved
    bool takes_button = false;                       // +0x3AD, the Spider Ball's, though it is only held
    Vector3 m_goes{0, 0, 0};                         // +0x3B0, the way along the surface that it is asked to go
    bool pushed_x = false;                           // +0x3BC, the stick was pushed to a side, and a ball on a surface didn't take it yet
    bool pushed_y = false;                           // +0x3BD, the stick was pushed up or down, and it wasn't taken yet
    // +0x3BE not kept, 2 bytes: padding
    Vector2 stick_taken{0, 0};                       // +0x3C0
    Vector2 stick_last{0, 0};                        // +0x3C8
    Vector2 stick_followed{0, 0};                    // +0x3D0, that a ball on a surface went by last
    float since_turned = 0;                          // +0x3D8, seconds since the stick was let go or went to the other side
    float since_x = 0;                               // +0x3DC, seconds since the stick was pushed to a side
    float since_y = 0;                               // +0x3E0, or up or down
    // +0x3E4 not kept, 4 bytes: that the stick was pushed to one side alone, which nothing reads
    Vector3 m_way_before{0, 0, 0};                   // +0x3E8, the way as the stick was turned
    Touch m_meets;                                   // +0x3F4, what it goes on to, in a move
    bool m_has_met = false;                          // +0x42C
    // +0x430 not kept, 4 bytes: seconds in which that doesn't change; nothing sets it but to 0
    float no_hold_seconds = 0;                       // +0x434, in which it doesn't hold on
    float spider_waits = 0.12f;                      // +0x438
    float keeps_look_seconds = 0;                    // +0x43C, that are left in which it neither begins nor ends to look like the Spider Ball: it was shaken off
    bool holds_what_is_new = false;                  // +0x440, in that time: what lies another way than what it was on
    StandsUp asks_for_samus = StandsUp::kNothing;    // +0x444
    float before_samus_seconds = 0;                  // +0x448, that must go by before it may
    bool m_holds_on = false;                         // +0x44C, the button is held, and it has the Spider Ball
    bool m_asks_to_hold = false;                     // +0x44D, it was pressed
    bool m_is_spider = false;                        // +0x44E, and looks like it
    float spider_seconds = 0;                        // +0x450
    bool m_lost_it = false;                          // +0x454, what it is on isn't there any more, or it goes from oil to a side that has none
    bool m_at_corner = false;                        // +0x455
    float in_oil_seconds = 0;                        // +0x458, that are left
    float oil_seconds = 0.25f;                       // +0x45C, at least
    bool slides_back = false;                        // +0x460, on oil, though the stick says up
    Vector3 m_boost_up{0, 0, 0};                     // +0x464, of the boost: across its way, as a surface's normal is to who goes along it
    bool was_thrown_now = false;                     // +0x470, by a bomb, in this step
    StringId moving_effect{"rolldust"};              // +0x474
    StringId oil_effect{"rolloil"};                  // +0x478
    StringId sliding_effect{"rolloilsliding"};       // +0x47C
    StringId change_material{"transformation"};      // +0x480
    StringId change_effect{"transformation_glow"};   // +0x484
    StringId impulse_effect{"impulse"};              // +0x488
    StringId fall_effect{"system/fx/generic/fall.bcptl"};                       // +0x48C
    StringId oil_fall_effect{"actors/characters/morphball/fx/oilimpact.bcptl"};   // +0x490
    // +0x494 not kept, 4 bytes: the dust, once it was looked for; so +0x49C and +0x4A0, the oil
    bool shows_dust = false;                         // +0x498
    bool shows_oil = false;                          // +0x4A4
    EntityHandle m_inside;                           // +0x4A8, the Queen, in whom it is
    bool m_was_in = false;                           // +0x4AC, the stick moved it there
    bool m_is_led_in = false;                        // +0x4AD, and the stick does nothing yet
    StringId impulse_shake;                          // +0x4B0
    // +0x4B4 not kept, 8 bytes: a function that nothing gives it
    uint32_t throws_since_ground = 0;                // +0x4BC, by bombs. It counts only while the player is slowed
    // +0x4C0 not kept, 12 bytes: the speed before a touch, which nothing reads
    Collider* m_waits_for_room = nullptr;            // +0x4CC, the collider that it takes once there is room for it
    bool rises_off_wall = false;                     // +0x4D0, as Samus did before: the stick does nothing
    // +0x4D1 not kept, 7 bytes: padding, and how long it doesn't rise, which nothing reads
    float falling_seconds = 0;                       // +0x4D8
    StringId m_ability_before{""};                   // +0x4DC, that was chosen when she took it in
    float no_fall_sound_seconds = 0;                 // +0x4E0, that are left: the ball doesn't sound twice as it falls and bounces
    bool m_meets_mouth = false;                      // +0x4E4, of the Queen while she is stunned: at the step's end she takes it in
    float m_comes_down = 0;                          // +0x4E8, below 0: so far, until it is as low as her mouth

    void end_rolling_sound();                        // at once. @ 0x001F2EC4 with 0
    void shaken_off();                               // the Spider Ball lets go, and can't hold on for a second. In 0x00257D00
    static float turn_to(const Vector3& away);                       // about z, from straight up; what its effects are turned by

    void end_change_of_look() const;                                 // or the rest of its glow would be there with the next ball. @ 0x001F32FC

 private:
    enum class Looks : uint8_t { kStays, kChanges, kFlashes };       // whether it looks like the Spider Ball, or no longer, as it changes its way
    // To another way of going about.
    void move_as(BallWay to, Looks how);                             // @ 0x003431A4
    void begin_moving_as(BallWay to, Looks how);                     // @ 0x0033B1D0
    void use_when_room(Collider& to);                                // @ 0x00185804
    void go_on_from_ceiling();                                       // @ 0x00342864
    void lose_speed_again();                                         // a part of several
    void ask_for_nothing();                                          // @ 0x0033AE0C
    void find_ground_below();                                        // @ 0x0033C208
    void hear(float delta);                                          // @ 0x003395C4
    void hear_forced_stick();                                        // @ 0x002DD9CC
    // The way it is asked to go. vtable +0xC8. @ 0x0033E674
    void ask_to_go(const Vector3& way, const Vector3* look, float how_much);
    bool cannot_steer() const override { return CPlayerMovement::cannot_steer() || rises_off_wall; }   // @ 0x005B2314
    void step_inside(float delta);                                   // the part of 0x0033CCE4 for that
    void roll(float delta);                                          // @ 0x0033B980, whatever way it moves
    struct Rolling {
        const StringId& file;
        uint32_t& sound;
        float volume, pitch;
        bool rises;                                                  // in pitch
    };
    Rolling rolling();                                               // what is heard the way that it goes now
    void sound_rolling(float delta);                                 // @ 0x0033F990
    void quiet_rolling(float delta);                                 // it goes slowly, or flies. @ 0x001F2EC4 with 1
    void move_through_level(StepFrame& frame);                       // vtable +0x108. @ 0x0033D7C4
    bool find_ground_at(const MoveOptions& options, const MoveState& state, const Vector3& down, float below, Touch& found) const;
    Vector3 toward_ground_in_move() const;
    void look_below(const MoveOptions& options, const MoveState& state);
    void come_to_ground(const MoveRound& round);                     // a part of 0x00341EC8
    void let_go_in_move(MoveState& state);                           // a part of that
    void find_outline(const Touch& given, const Collider& on);       // a part of 0x0033F73C
    void fall_into_gap();                                            // @ 0x00342974
    void change_or_hold();                                           // to Samus, by the stick pushed up, or on to a wall, by the button. @ 0x0033EF2C
    void count(float delta);                                         // @ 0x0033C40C
    bool stands() const;                                             // @ 0x005AFC1C
    float running_speed() const;                                     // @ 0x005B2348
    void go_faster(const Vector3& along, float delta);               // @ 0x003376E8
    void slow_down(const Vector3& along, float delta);               // @ 0x0033B0D4
    void add_its_gravity(const Vector3& along);                      // @ 0x00339420
    bool may_jump();                                                 // with the Spring Ball, from a floor that holds it. @ 0x00342FD0
    void jump();                                                     // vtable +0x128. @ 0x00342B48
    void jump_began();                                               // @ 0x00342E78
    Vector3 turned_by_rolling(const Vector3& angles, const Vector3& to, float turned) const;   // @ 0x00340100

    // --- the Spider Ball ---
    static constexpr uint32_t kNoEdge = 0xFFFFFFFF;
    bool is_on_surface() const { return moves_as != BallWay::kRolls && moves_as != BallWay::kFlies; }
    bool has_spider_ball() const;
    void set_holds_on(bool on) { m_holds_on = on && has_spider_ball(); }   // @ 0x0033C3C0
    void look_like_spider(bool on, bool flashes);                    // @ 0x0033E830
    void show_part_of_spider(bool shown) const;                      // of its model
    bool is_fast_on_surface() const;                                 // half as fast as it goes at most; then dust or oil is seen
    Vector3 angles_of_its_way() const;
    void show_dust();                                                // a part of 0x0033AE60
    void end_dust();
    void show_oil();                                                 // a part of 0x003432AC
    void end_oil();
    void splash_oil() const;                                         // @ 0x0034034C
    void show_impact(const Touch& on, float turned, float scale) const;   // a part of 0x00341EC8, and of 0x0033F458
    float flattest() const;                                          // @ 0x00341E98
    Vector3 surface_normal() const;                                  // @ 0x005B2038
    Vector3 along_surface(bool as_on_ground) const;                  // @ 0x005B2220
    Vector3 toward_ground() const;                                   // where the ground is looked for; a part of several
    bool may_hold(const Touch& touch) const;                         // @ 0x005B1788
    bool may_begin_to_hold(const Touch& touch);                      // a part of 0x00337A2C and 0x0033EF2C
    void find_in_its_way(const Vector3& place, FirstTouch& found);   // what a slightly smaller ball there touches
    Touch in_its_way(const Vector3& place, const Vector3& from);     // a wall that a slightly smaller ball there touches. @ 0x005B1C44
    Touch in_its_way(const Touch& on);                               // the same where it would be on that. @ 0x005B1A38
    bool find_surface(float below, const Vector3& down, Touch& found);   // @ 0x0033FF40
    void hold(const Touch& touch);                                   // @ 0x00341238

    // --- the Spider Boost ---
    bool flies() const { return moves_as == BallWay::kFlies; }
    void set_out();                                                  // a part of 0x0033B1D0
    void end_flight();                                               // what is seen and heard of it. The same
    void set_boost_effect(const Vector3& at, const Vector3& goes) const;   // @ 0x0033C69C
    void show_flight(float delta);                                   // a part of 0x0033B980
    bool hits_in_flight(const Touch& touch, MoveState& state);       // someone, whom it hurts, or a block that gives way. A part of 0x00337A2C
    void end_at_wall(MoveState& state);                              // @ 0x0033F458
    void stop_flight(const Touch& on, Vector3& place);               // it takes hold there, or only rolls. @ 0x00341684
    void make_room(Vector3& place);                                  // @ 0x0034145C
    void stop_flight_when_hit();                                     // a part of 0x0034093C

    void listen_to_what_it_meets();                                  // @ 0x0033FD98
    std::vector<Handle<Collider>> m_listens_to;                      // ours alone: it may still be one that it left long ago
    void begin_to_hold(const Touch& touch);                          // a part of 0x00337A2C
    void look_for_something_to_hold();                               // a part of 0x0033EF2C
    bool stops_at(const Touch& touch);                               // @ 0x0033F860
    bool goes_on_to(const Touch& touch);                             // @ 0x00340668
    bool find_edges(const Touch& touch, bool goes_on);               // of the outline that is touched. False: there is none. @ 0x00338B0C
    void forget_edges() { m_polygons = nullptr, m_polygon = nullptr, m_edge = kNoEdge; }
    void stay_on_surface();                                          // @ 0x003380EC
    void stay_on_box(const CircleShape& its, const Collider& on);    // a part of it
    void put_on(const Vector2& at, const Vector2& away, float radius, float depth);   // its own place; a part of it
    void turn_contacts(uint32_t edge, const Contact& to);            // what is kept and the ground, but not what they are made of. @ 0x00541DAC
    void push_out_of_corner();                                       // @ 0x00341568
    void find_oil();                                                 // @ 0x0033D224
    void slide_on_oil();                                             // @ 0x0033DBF4
    static Vector3 one_of_eight(const Vector3& way);                 // up, down, a side, or half way between two of them. @ 0x005B1DF8
    float ride_along();                                              // what it is on turns, by so much. @ 0x00340FF0
    bool follow_stick(float& much);                                  // to a way along the surface. A part of 0x003395C4
    // Which edge comes next when the stick is pushed straight at the surface or away from it, and how far that one goes along with the stick.
    bool choose_edge(const Vector2& along, const Vector2& stick, bool met_another, float& goes, float& much);
    float along_box(const BoxShape& box, const Vector2& stick) const;
    void step_on_surface(float delta);                               // @ 0x0033AE60, 0x003432AC
    void jump_off(float speed);                                      // a part of 0x00342B48
};

}  // namespace msr::game
