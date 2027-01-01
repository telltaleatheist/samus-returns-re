// The nodes of behavior trees of creatures that keep to a path along the ground or along walls: which way it goes there, how far, and where its target is on it. docs/ai.md.
#pragma once
#include "game/base/string_id.h"
#include "game/behavior/behaviors.h"
#include "game/world/attack.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// It turns round, by an action. vtable 0x006E0EF4
class CTurnAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077DCF4
    static void declare(Declare<CTurnAction>& d);                    // @ 0x00279FD8
    const CClass* get_class() const override { return &s_class; }
    void begin() override { m_turns = true; }                        // @ 0x0027A00C
    BehaviorStatus run(float delta) override;                        // @ 0x00279EE4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00279FD0

    bool m_turns = false;                            // +0x18, still to do; nothing sets it before it begins
    bool m_waits = false;                            // +0x19, until it is round
};

// Goes to one side for as long as it isn't stopped. On walls that is the one to which its place on the path has it look. vtable 0x006E1394
class CGotoSideAction : public CGotoAction,          // +0x00
                        public StepListener {        // +0x2C, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x0077D794
    static void declare(Declare<CGotoSideAction>& d);                // @ 0x0027C948
    const CClass* get_class() const override { return &s_class; }
    CGotoSideAction() = default;                                     // @ 0x0027C794
    ~CGotoSideAction() override { listen_to(nullptr); }              // @ 0x0027CE1C
    void begin() override;                                           // @ 0x0027CBBC
    BehaviorStatus run(float delta) override;                        // @ 0x0027C830
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027C928
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x0027CA98
    void stepped(How how) override { if (how == How::kStopped) m_stopped = true; }   // @ 0x0027C930

    bool m_looks_along = true;                       // +0x18
    float m_goes = 0;                                // +0x1C, this time: 1 to the right, -1 to the left
    float m_side = 1.0f;                             // +0x20
    StringId m_side_name{""};                        // +0x24, a value's that is used instead
    bool m_by_path = false;                          // +0x28, the way that it looks on its path goes before both: 1 as the path goes
    bool m_stopped = false;                          // +0x29
    ObjectRef m_moves;                               // +0x38, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};

// How far its path goes from where it stands to both sides; it is made anew. vtable 0x006E1E30
class CSetPathLimitAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0077DB68
    static void declare(Declare<CSetPathLimitAction>& d);            // @ 0x00289190
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0028901C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00289188

    float m_after = -1.0f;                           // +0x18, clockwise round a rock; -1 for any length, as in CAIComponent
    StringId m_after_name{""};                       // +0x1C, a value's that is used instead
    StringId m_after_place{""};                      // +0x20, where there is no such value: the x of this one
    float m_before = -1.0f;                          // +0x24, the other way
    StringId m_before_name{""};                      // +0x28
    StringId m_before_place{""};                     // +0x2C

 private:
    bool limit(float usual, const StringId& number, const StringId& place, float* out) const;
};

// Its target is on the side that it looks to. vtable 0x006E15A4
class CIsTargetInFront : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x007803F4
    static void declare(Declare<CIsTargetInFront>& d);               // @ 0x0027E15C
    const CClass* get_class() const override { return &s_class; }
    // For one that doesn't keep to a path the original goes by the edge that it stands on, and here the answer is no: of those that ask only the
    // stronger Drivel is such, and it flies. @ 0x0027E248, with 0x002B7460
    bool holds() const override;

    bool m_by_distance = false;                      // +0x1B, the way to it along the path is shorter ahead than behind
    bool m_by_navigation = false;                    // +0x1C, by where its navigation has it go
    bool m_by_path = false;                          // +0x1D, by which line of the path the target is at, where that isn't its own
};

// vtable 0x006E3228
class CIsTargetReachableCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x00780854
    static void declare(Declare<CIsTargetReachableCondition>& d);    // @ 0x00296BF8
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00296EEC

    float m_seconds = -1.0f;                         // +0x1C, that it was within reach so far; below 0: it is now
    StringId m_seconds_name{""};                     // +0x20, a value's that is used instead
    float m_most_distance = -1.0f;                   // +0x24, along a path with limits; -1 for any
    StringId m_most_distance_name{""};               // +0x28
    bool m_only_ahead = false;                       // +0x2C, that distance
    bool m_in_front = false;                         // +0x2D, it must be
    bool m_behind = false;                           // +0x2E
    Sight m_sight = Sight::kNone;                    // +0x30, what must see it
};

// Puts an effect of its creature's on or off. vtable 0x006E1054
class CSetFXAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077D1B4
    static void declare(Declare<CSetFXAction>& d);                   // @ 0x0027A458
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027A520
    BehaviorStatus run(float delta) override;                        // @ 0x0027A42C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027A450

    StringId m_effect{""};                           // +0x18
    bool m_on = true;                                // +0x1C
    bool m_ends = false;                             // +0x1D, at once
    bool m_done = false;                             // +0x1E
};

// vtable 0x006E2CB0
class CIsTargetOnLeftCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0078073C
    static void declare(Declare<CIsTargetOnLeftCondition>&) {}       // @ 0x0029126C
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00291270
};

// Its path was made anew less than so many seconds ago. vtable 0x006E214C
class CIsNavPathRegenerated : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077FDFC
    static void declare(Declare<CIsNavPathRegenerated>& d);          // @ 0x0028BA10
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028BA44

    float m_seconds = 1.0f;                          // +0x1C
};

// A place that a value has is over its path. vtable 0x006E1D78
class CPosOnPathCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077F30C
    static void declare(Declare<CPosOnPathCondition>& d);            // @ 0x00288328
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00288408

    StringId m_place{""};                            // +0x1C
    float m_within = 0;                              // +0x20, for its makers' eyes: the original doesn't read it either
};

// Where it stands is good for a new home: a part of the level, not a block, and straight enough to both sides. The value has the place from then on. vtable 0x006E21A8
class CIsNewHomeEstablished : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077F7F8
    static void declare(Declare<CIsNewHomeEstablished>& d);          // @ 0x0028BAF4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028BB78

    StringId m_value{""};                            // +0x1C
    StringId m_entity_name{""};                      // +0x20, of a value that has another's name, whose path and place count then

 private:
    bool is_good(const CEntity& whose) const;                        // @ 0x005A5578
};

// Nothing that stops it is between it and its target. vtable 0x006E2888
class CIsTargetInLOSCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x00780480
    static void declare(Declare<CIsTargetInLOSCondition>& d);        // @ 0x0028FCD4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028FE2C

    Sight m_sight = Sight::kPosition;                // +0x1C, there four bytes
    Vector3 m_beside{0, 0, 0};                       // +0x20
    Vector3 m_beside_target{0, 0, 0};                // +0x2C
    int32_t m_pieces = 3;                            // +0x38, of a curve
};

// A place that a value has is no farther ahead on its path than that. vtable 0x006E2AEC
class CDistanceInPathCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0077EF44
    static void declare(Declare<CDistanceInPathCondition>& d);       // @ 0x00290934
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00290A48

    StringId m_place{""};                            // +0x1C
    float m_within = 0;                              // +0x20
    bool m_with_rest = false;                        // +0x24, how far the place is from the path counts too
};

// Its path goes on that far. Which way it goes doesn't matter as much as it should: see holds(). vtable 0x006E2C54
class CHasSpaceInPathCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077F05C
    static void declare(Declare<CHasSpaceInPathCondition>& d);       // @ 0x00291100
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00291148

    float m_needed = 0;                              // +0x1C
};

// Until it went that far, or its movement was stopped. vtable 0x006E25C0
class CWaitForDistanceAction : public CBaseAction,   // +0x00
                               public StepListener { // +0x38, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0077DD80
    static void declare(Declare<CWaitForDistanceAction>& d);         // @ 0x0028DB04
    const CClass* get_class() const override { return &s_class; }
    CWaitForDistanceAction() = default;                              // @ 0x0028DE40
    ~CWaitForDistanceAction() override { listen_to(nullptr); }       // @ 0x0028DEC4
    void begin() override;                                           // @ 0x0028DC64
    BehaviorStatus run(float delta) override;                        // @ 0x0028DA54
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028DAE0
    void ends(BehaviorStatus) override;                              // @ 0x0028DBE4
    void stepped(How how) override { if (how == How::kStopped) m_left = 0; }   // @ 0x0028DAE8

    float m_distance = 1.0f;                         // +0x18
    StringId m_distance_name{""};                    // +0x1C, a value's that is used instead
    Vector3 m_last{0, 0, 0};                         // +0x20, its place a step ago
    float m_left = 0;                                // +0x2C
    bool m_at_least_a_step = false;                  // +0x34
    bool m_first = false;                            // +0x35
    ObjectRef m_moves;                               // +0x44, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};
}  // namespace msr::game
