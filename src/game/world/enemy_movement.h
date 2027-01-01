// How a creature moves through the air: the way that its AI asks for, and the action that shows it. docs/enemy-movement.md.
#pragma once
#include <cstdint>

#include "game/collision/plane.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/ground_walk.h"

namespace msr { class NamedValues; }

namespace msr::game {

class CAIComponent;

// Who hears how each step of a creature's movement went.
class StepListener {
 public:
    static constexpr uint32_t k3dsSize = 0xC;
    enum class How : int32_t { kStays = 1, kForward = 2, kBack = 3, kStopped = 6 };   // up and down count as back
    virtual ~StepListener() = default;
    virtual void stepped(How how) = 0;
};

// vtable 0x006CD730. Left out: that the ground it stands on tells it of a change (+0x1F4, 0x002B9584): in each step it looks for it anyway. docs/enemy-movement.md
class CEnemyMovement : public CCharacterMovement,    // +0x00
                       public ActionEndListener {    // +0x3CC
 public:
    using State = CCharClassEnemyMovement::State;
    static constexpr uint32_t k3dsSize = 0x3E4;
    static CClass s_class;   // @ 0x00799CD4
    static void declare(Declare<CEnemyMovement>& d);                 // @ 0x002B8AE8
    const CClass* get_class() const override { return &s_class; }

    CEnemyMovement();                                                // @ 0x002BCD40
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x002BCD24
    void pre_begin_play() override { has_states = its != nullptr; }             // @ 0x002B72A4
    void begin_play() override;                                      // @ 0x002BC998
    void renew() override;                                           // @ 0x002B7698
    void put_away() override;                                        // @ 0x002B7F28
    void take_step(float delta) override;                            // @ 0x002B7530
    void air_changed() override;                                     // @ 0x002B7C24
    bool falls() const override { return may_fall && CCharacterMovement::falls(); }   // @ 0x002B71CC
    float motion_speed() const override;                             // @ 0x005A9208
    void ask_for(const Vector3* way, const Vector3* look, const float* how_much) override;   // @ 0x002B951C
    void find_ground_height(StepFrame& frame) override;              // @ 0x002B7174

    // Of the mover, for each contact, and after each round: whether it is stopped, and whether it stands on something. @ 0x002B705C, 0x002BC08C
    bool touched(const Touch& touch, const MoveRound& round) override;
    void round_done(const MoveRound& round) override;
    // Starts the action that turns it round, if it has one: whether it has. `only_after`: once the action at play is over. vtable +0x118. @ 0x002BC504
    virtual bool turn_round(bool only_after = false);
    // One that follows the ground turns to who plays, on its path, and its navigation has it stand. vtable +0x124. @ 0x002BC69C
    virtual void turn_to_player();
    virtual Vector3 angles_on_path() const;                          // for its feet to be on the ground. vtable +0x128. @ 0x005A9138
    virtual void was_frozen();                                       // it may turn at once, by its settings. vtable +0x12C. @ 0x002BC654
    // Whether it may go from one place to another, and as far as it may: not past the ends of its path, nor the box around Samus. Without `is_limited` nothing is written.
    // vtable +0x138. @ 0x002BA748
    virtual bool may_go(const Vector3& from, const Vector3& to, Vector3* out) const;

    // Its AI asks it to go that way, to look that way, and how much; null for what stays. vtable +0xC8. @ 0x002B8B7C
    virtual void ask_to_go(const Vector3* way, const Vector3* look, const float* how_much);
    virtual void set_angles(Vector3& /*angles*/) {}                  // vtable +0x130, for how it moves. @ 0x002BCD3C
    virtual bool turns_as_it_moves() const { return false; }         // vtable +0x134. @ 0x002B9BA4

    // The path of its AI is a new one: where on it it is. In the air without a line of it. With "Turn" in its action it looks once more at the end of that. @ 0x002BB460
    void take_path(const GroundPath& path);

    // A block changed beside it: what it touches is the ground that is under it now, or nothing, and then it is in the air. @ 0x002B9820
    void find_ground_again();

    ActionAsked action_to_show();                                    // as its state has it, vtable +0x1C of that
    virtual Vector2 looks_on_path() const;                           // to which side it means to go on. vtable +0x14C. @ 0x005A9248

    Vector2 stands_up() const;                                       // away from the ground, but upright on two legs. @ 0x005A8F6C
    void go_over_to(State to);                                       // that, and its AI hears of it. @ 0x002BC838
    void set_state(MemoryStream& given);                             // "SetState". @ 0x002BC8A0
    void happened(int16_t kind, NamedValues& arguments);             // event 95 of its action: the same. @ 0x002B93FC

    void tells(StepListener& who);                                   // from now on. @ 0x002B90FC
    void no_longer_tells(const StepListener& who);                   // @ 0x002BA5B8

    Vector3 asked_way{0, 0, 0};                      // +0x1F8, for the next step
    Vector3 asked_look{0, 0, 0};                     // +0x204
    float asked_how_much = 0;                        // +0x210
    bool has_ground_height = true;                   // +0x214
    bool may_fall = true;                            // +0x215
    float since_turn = 0;                            // +0x218, seconds
    // What it shows: 0 anything, 1 it stays, 2 and 3 forward and back, 4 and 5 up and down, 6 it was stopped.
    uint8_t shows = 0;                               // +0x21C
    bool is_limited = true;                          // +0x21D
    State state = State::kUnset;                     // +0x228, there the state itself, whose number is at its +0x08
    // +0x22C not kept, 4 bytes: the state before
    bool has_states = false;                         // +0x230, there how many: they are put in the machine of its states before play begins
    // +0x234 not kept, 32 bytes: which
    // +0x254 not kept, 7 bytes: the state that is asked for, and what could put it off, which nothing ported does
    GroundWalk walk;                                 // +0x25C. Its m_onward is that it looks to the right, as it begins
    bool takes_class_scale = false;                  // +0x301, at each step
    List<StepListener*> listeners;                   // +0x308. In the original with those who join and leave while they are told (+0x320, +0x338), for after it
    float seconds_flying = 0;                        // +0x354
    float seconds_not_flying = 0;                    // +0x358
    bool looks_for_ground = true;                    // +0x35C, to follow
    bool shows_fall = true;                          // +0x35D, not since it began
    // +0x360 not kept, 128 bytes: the four states but for the next, itself as who hears of an action's end (+0x3CC), and +0x3DC, below
    StringId side_walk{""};                          // +0x3C0, how one that is seen from the side walks: its settings', from when it goes over to that
    bool pushed_by_electric_blow = false;            // +0x3DC, in this step: then it is pushed out of walls in two rounds at least
    const CCharClassEnemyMovement* its = nullptr;    // +0x3E0, its settings

 protected:
    virtual ActionAsked walking_action();                            // as that state has it, vtable +0x1C of it. @ 0x003B0AE4
    float leans_on_path() const;                                     // with the ground, but not on two legs
    Motion motion_of(StepFrame& frame) const;                        // for the mover, with the speeds that it has now
    void take_moved(const Moved& moved, StepFrame& frame);
    // Other parts of it than the one that it moves with, before that one; what they meet changes its speed. vtable +0x13C. @ 0x002BC500
    virtual void move_front(StepFrame& /*frame*/, MoveState& /*state*/) {}
    void ask_next(const Vector3* way, const Vector3* look, const float* how_much);   // what isn't given stays as in this step

 private:
    void stand_on_wall();                                            // of one that walks on walls, as it begins. In 0x002BC998, with 0x002B71E4
    void change_state(State to);                                     // @ 0x006A9920
    void change_state(const char* name);             // or by no known name nothing. In 0x002BC8A0 and 0x002B93FC
    void find_line(const GroundPath& path);                          // @ 0x002BB8B0
    bool action_ended(const Action& ended) override;                 // that it turned round by. @ 0x002BAC8C
    void find_radius();                                              // for a walker without one. In 0x002B9BAC, 0x002BB8B0
    void step_on_path(float delta, CAIComponent& ai);                // vtable +0x140. @ 0x002B9BAC
    // Where the action for how it walks takes it on its path, and how it stands there. @ 0x002BBB34
    void go_along_path(StepFrame& frame, const GroundPath& path, Vector3& new_look);
    void step_to_ground(float delta);                                // before it has a path. vtable +0x144. @ 0x002BBE28
    bool past_path(const CAIComponent& ai, const Vector3& from, const Vector3& to, Vector3* out) const;   // the end, by that step. The other way round @ 0x002B9730
    void take_place(const Vector3& there);                           // its entity
    void end_step(float delta);                                      // what the steps on the path and in the air end with
    void fly(float delta);                                           // vtable +0x148. @ 0x002BACF0
    void show_turn();                                                // it is seen to turn bit by bit, but by an action at once. Inline in 0x002BACF0, 0x002B9BAC, 0x002BBE28
    bool turned_by_action() const;                                   // @ 0x005B3F00
    bool is_turned(StepFrame& frame) const;                          // from one side to the other in this step, by its settings; in 0x002BACF0
    virtual void move_through_level(StepFrame& frame);               // vtable +0x108. @ 0x002B80C4
    void tell_step() const;                                          // @ 0x006ABFB8
    void end_fall_or_stop();                                         // vtable +0x110. @ 0x002B8050
    StringId stopped_action() const;                                 // as its state has it, vtable +0x20 of that. @ 0x00371F58, 0x003B0ACC, 0x003A12CC, 0x00371FB0
    // Starts the action for how it moves, and goes by that one instead. Not when that one can't go anywhere. @ 0x002BA2B0
    void show_move(StepFrame& frame, Vector3& new_look);
    StringId flying_action(float* seconds);                          // @ 0x003A12D8
    ActionAsked side_action();                                       // of one that is seen from the side, which it may turn round. @ 0x00371FBC
};

// One that is seen from the side, and looks left or right. vtable 0x006D2968
class CSideEnemyMovement : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3F4;
    static CClass s_class;   // @ 0x00791754
    static void declare(Declare<CSideEnemyMovement>&);
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // @ 0x0034E150
    bool keeps_its_angles() const override;                          // @ 0x005B3280
    // It looks where it goes, and `look` counts for nothing. @ 0x0034DF3C
    void ask_to_go(const Vector3* way, const Vector3* look, const float* how_much) override;
    void set_angles(Vector3& angles) override;                       // @ 0x0034E1E8
    void was_frozen() override;                                      // it turns to the right, but for one on walls. @ 0x0034E0F8
    bool turns_as_it_moves() const override { return its && its->turns_as_it_moves; }   // @ 0x0034E024
    Vector3 angles_on_path() const override;                         // about y as it is. @ 0x005B31E8
    bool turn_round(bool only_after = false) override;               // its actions are those of its other side then. @ 0x0034E040
    Vector2 looks_on_path() const override { return plane::xy(line_it_looks_along()); }   // @ 0x005B329C
    Vector3 line_it_looks_along() const;                             // its own, by its side; nothing without a path. vtable +0xD8. @ 0x005B30E8

    // +0x3E4 not kept, 4 bytes: its settings once more
    Vector3 first_angles{0, 0, 0};                   // +0x3E8
};

// vtable 0x006CF450
class CGulluggMovement : public CSideEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x3F8;
    static CClass s_class;   // @ 0x00786688
    static void declare(Declare<CGulluggMovement>&);
    const CClass* get_class() const override { return &s_class; }

    void ask_to_go(const Vector3* way, const Vector3* look, const float* how_much) override;   // @ 0x0034DE50
    void set_angles(Vector3& angles) override;                       // @ 0x0034E1BC

    bool looks_along = false;                        // +0x3F4, turned the way that it is told to look
};

}  // namespace msr::game
