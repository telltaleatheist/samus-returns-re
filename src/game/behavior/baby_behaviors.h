// The nodes of the Baby Metroid's behavior tree. docs/baby.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/behavior/base_condition.h"
#include "game/behavior/behaviors.h"
#include "game/collision/boxes.h"
#include "game/math/vector2.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"
#include "game/world/scenario.h"

namespace msr::game {

struct Block;

struct NavigationOrder;

// It flies after the place that its AI looks for beside Samus, on ways around walls, the faster the farther it is; and meanwhile it now and then does something of its own,
// or flies to her other side. vtable 0x006E30CC
class CBabyHatchlingFollowAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0xFEC;
    static CClass s_class;   // @ 0x0077E254
    static void declare(Declare<CBabyHatchlingFollowAction>& d);     // @ 0x002955B4
    const CClass* get_class() const override { return &s_class; }

    CBabyHatchlingFollowAction() = default;                          // @ 0x00296354
    void happened(int16_t, NamedValues*) override { m_may_choose = true; }   // @ 0x00295A40
    void begin() override;                                           // @ 0x00295E80
    BehaviorStatus run(float delta) override;                        // @ 0x002946D8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00294AF4
    void ends(BehaviorStatus how) override;                          // it stands where it is, and is no more on the other side. @ 0x00295D08

    enum class State : int32_t { kRests = 0, kRuns = 1, kPlays = 2, kTurns = 3 };   // she is in the air: it runs. Plays: something of its own

    FoundWay m_way;                                  // +0x18, there; of one line
    Vector2 m_from{0, 0};                            // +0xF68, where it was last in a polygon
    Vector2 m_goal{0, 0};                            // +0xF70
    float m_speed_now = 1.0f;                        // +0xF78
    float m_reached = 20.0f;                         // +0xF7C, so near it stops
    // +0xF84 not kept, 4 bytes: the level's polygons
    uint16_t m_own_polygon = NavMesh::kNowhere;      // +0xF88
    uint16_t m_goal_polygon = NavMesh::kNowhere;     // +0xF8A
    float m_far = 500.0f;                            // +0xF8C, from there on it is as fast as it can
    StringId m_rest{"relax"};                        // +0xF90, its actions
    StringId m_run{"run"};                           // +0xF94
    StringId m_special{"relaxspecial"};              // +0xF98, with a number after it
    StringId m_turn{"turn"};                         // +0xF9C, with a number and the side after it
    float m_speed = 1.0f;                            // +0xFA0
    int32_t m_specials = 1;                          // +0xFA4, how many there are
    float m_special_chance = 0.1f;                   // +0xFA8
    bool m_may_choose = false;                       // +0xFAC, its action has told something since the last step
    // +0xFB0 not kept, 4 bytes: seconds that nothing found counts
    float m_between_specials = 2.0f;                 // +0xFB4, seconds; nothing found goes by it, nor by m_between_turns
    float m_turn_chance = 0.1f;                      // +0xFB8
    float m_both_chances = 0;                        // +0xFBC
    // +0xFC0 not kept, 4 bytes: as +0xFB0
    float m_between_turns = 2.0f;                    // +0xFC4
    float m_turn_speed = 1.0f;                       // +0xFC8
    int32_t m_turns = 1;                             // +0xFCC
    bool m_turned_last = true;                       // +0xFD0, its last own thing was a turn. As if it were so it begins with a special one
    int32_t m_last = -1;                             // +0xFD4, the number of that
    State m_state = State::kRests;                   // +0xFD8
    float m_away = 0;                                // +0xFDC, from its goal
    // +0xFE0 not kept, 4 bytes: a handle to its animation
    bool m_time_is_slow = false;                     // +0xFE4, by Phase Drift
    float m_hurries_for = 0;                         // +0xFE8, seconds left, from when that is over

 private:
    bool find_goal();                                // vtable +0x4C. @ 0x00295554
    bool set_off(const Vector2& from);               // on a new way; false without one
    void say_how();                                  // @ 0x00294C78
    void change_state();                             // @ 0x0029506C
    State choose() const;                            // @ 0x002953F0
    void play_special();                             // @ 0x00295A4C
    void play_turn();                                // @ 0x00295B78
    int32_t another(int32_t of, bool same_kind) const;   // number, and hardly the last one's again; in those two
    void find_side() const;                          // whether it stays on the other one. @ 0x00294AFC
    bool plays(const StringId& part) const;          // an action with that in its name
    void play(const StringId& action, float seconds, int32_t frame) const;
    void play_rest() const;
};

// The depth that it flies at goes to another one. Runs until it is there. vtable 0x006E2A3C
class CBabyHatchlingChangeSnap : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0077E13C
    static void declare(Declare<CBabyHatchlingChangeSnap>& d);       // @ 0x002905A8
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0029066C
    BehaviorStatus run(float delta) override;                        // @ 0x0029053C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x002905A0

    float m_depth = 0;                               // +0x18
    StringId m_depth_name{""};                       // +0x1C, a value that says it in its place
    float m_speed = 100.0f;                          // +0x20, each second
    float m_to = 0;                                  // +0x24
    BehaviorStatus m_goes = BehaviorStatus::kNone;   // +0x28
};

// Puts it near her where nobody sees it (CBabyHatchlingAIComponent::jump_out_of_view). vtable 0x006E3B74
class CBabyHatchlingTeleportOutOfFrustum : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077E51C
    static void declare(Declare<CBabyHatchlingTeleportOutOfFrustum>&) {}   // @ 0x0029B470
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0029B478
    BehaviorStatus run(float) override { return m_went; }            // @ 0x0029B460
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0029B468

    BehaviorStatus m_went = BehaviorStatus::kNone;   // +0x18
};

// It keeps to its wall of crystal, or looks for others again. vtable 0x006E34F0
class CBabyHatchlingLockTargetBlock : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077E2E0
    static void declare(Declare<CBabyHatchlingLockTargetBlock>& d);  // @ 0x002981DC
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00298238
    BehaviorStatus run(float) override { return m_went; }            // @ 0x002981CC
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x002981D4

    BehaviorStatus m_went = BehaviorStatus::kNone;   // +0x18
    bool m_locks = true;                             // +0x19
};

// Samus uses a station, an elevator or the like. vtable 0x006E3D30
class CBabyHatchlingIsSamusUsingCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F53C
    static void declare(Declare<CBabyHatchlingIsSamusUsingCondition>&) {}   // @ 0x0029BA28
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029BA2C
};

// Its goal is so near. vtable 0x006E3E98
class CBabyHatchlingDistanceToTargetPointLessThan : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077F424
    static void declare(Declare<CBabyHatchlingDistanceToTargetPointLessThan>& d);   // @ 0x0029C5BC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029C650

    float m_near = 0;                                // +0x1C
    bool m_to_block = false;                         // +0x20, its wall of crystal
};

// It has found a wall of crystal, for so long, and she hardly moves. vtable 0x006E333C
class CBabyHatchlingHasTargetBlock : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077F4B0
    static void declare(Declare<CBabyHatchlingHasTargetBlock>& d);   // @ 0x00297CA4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00297CEC

    float m_for = 0;                                 // +0x1C, seconds
};

// It flies to its wall of crystal. vtable 0x006E3D8C
class CBabyHatchlingNavigateToTargetBlock : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x0077E36C
    static void declare(Declare<CBabyHatchlingNavigateToTargetBlock>& d);   // @ 0x0029BD14
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0029BFCC
    BehaviorStatus run(float delta) override;                        // @ 0x0029BB04
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0029BB4C
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x0029BEA8

    float m_far = 500.0f;                            // +0x18
    bool m_stops = false;                            // +0x1C
    float m_least_speed = 0;                         // +0x20
    float m_speed = 1.0f;                            // +0x24
    float m_reached = 20.0f;                         // +0x28
    Vector2 m_goal{0, 0};                            // +0x2C, the block's middle
    BehaviorStatus m_goes = BehaviorStatus::kNone;   // +0x34

 private:
    bool say_how();                                  // true: it is there. @ 0x0029BB54
};

// And eats it. vtable 0x006E395C
class CBabyHatchlingDestroyTargetBlock : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077E1C8
    static void declare(Declare<CBabyHatchlingDestroyTargetBlock>& d);   // @ 0x0029AD34
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0029AD9C
    BehaviorStatus run(float delta) override;                        // @ 0x0029ACF8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0029AD2C

    BehaviorStatus m_went = BehaviorStatus::kNone;   // +0x18
    bool m_waits = false;                            // +0x19, until the block is gone, which it is at once
    const Block* m_block = nullptr;                  // +0x1C
};

// While she uses something: it flies to its place beside her, or in the elevator, and plays something for that. vtable 0x006E2F1C
class CBabyHatchlingOnUseAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0077E3F8
    static void declare(Declare<CBabyHatchlingOnUseAction>& d);      // @ 0x002932EC
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x002937A4
    BehaviorStatus run(float delta) override;                        // @ 0x002930E8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00293284
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x00293680

    Vector2 m_goal{0, 0};                            // +0x18
    float m_speed = 1.0f;                            // +0x20
    StringId m_run{"run"};                           // +0x24
    StringId m_teleport_begins{"teleportinit"};      // +0x28
    StringId m_teleport_ends{"teleportend"};         // +0x2C
    StringId m_special{"relaxspecial"};              // +0x30
    StringId m_exception{"useelevator"};             // +0x34, an action of hers with a speed of its own
    float m_exception_speed = 1.0f;                  // +0x38
    bool m_played = false;                           // +0x3C, what belongs to what she does has begun
    // +0x44 not kept, 4 bytes: a handle of its animation

 private:
    bool find_goal();                                // vtable +0x4C. @ 0x0029328C
    void go() const;                                 // @ 0x00293580
};

// In the second part of Ridley's fight, with its action `ridleystage2`: it flies to and fro behind the ship as Samus does before it, on a path of the level. vtable 0x006E3544
class CBabyHatchlingSamusShipAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x0077E484
    static void declare(Declare<CBabyHatchlingSamusShipAction>& d);  // @ 0x0029869C
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x002986D4
    BehaviorStatus run(float delta) override;                        // @ 0x00298554
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00298694

    StringId m_path{""};                             // +0x18, of the level
    const LevelPath* m_way = nullptr;                // +0x1C
    std::vector<float> m_parts;                      // +0x20, between two places of it, as shares of its length; room for 16
    Bounds2 m_room{{0x1.fffffep127f, 0x1.fffffep127f}, {-0x1.fffffep127f, -0x1.fffffep127f}};   // +0x64
    float m_at = 0;                                  // +0x74, on the way, 0 to 1
    int32_t m_last = -1;                             // +0x78, what it played

 private:
    float where_she_is() const;                      // as a share of the room, without its ends. @ 0x005A5C84
    void put_at(float share) const;                  // on its way. At the very end it stays where it is. @ 0x00298290
};

}  // namespace msr::game
