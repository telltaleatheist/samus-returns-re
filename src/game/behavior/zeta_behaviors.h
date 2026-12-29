// The nodes of a Zeta Metroid's tree: what it is on, how long it has been there, and how it goes from the floor to a wall and to the ceiling. docs/zeta.md.
#pragma once
#include <cstdint>

#include "game/behavior/gamma_behaviors.h"
#include "game/behavior/value_behaviors.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/zeta_movement.h"

namespace msr::game {

// It is on the floor, a wall or the ceiling, on a wall with its head up or down if that is asked too, and came there from the one that is asked. vtable 0x006E3648
class CZetaIsOnSurfaceTypeCondition : public CBaseCondition {
 public:
    using Surface = CZetaMovement::Surface;
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078CFAC
    static void declare(Declare<CZetaIsOnSurfaceTypeCondition>& d);  // @ 0x00298D50
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00298ED8

    enum class OnWall : int32_t { kAny, kUpright, kUpsideDown };
    Surface m_before = Surface::kNone;               // +0x1C, none: any
    Surface m_now = Surface::kNone;                  // +0x20
    OnWall m_on_wall = OnWall::kAny;                 // +0x24
};

// How many attacks it has made there. vtable 0x006E3E3C
class CZetaNumAttacksOnCurrentSurfaceCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078CE94
    static void declare(Declare<CZetaNumAttacksOnCurrentSurfaceCondition>& d);   // @ 0x0029C328
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029C444

    int32_t m_number = 0;                            // +0x1C
    StringId m_number_name{""};                      // +0x20, a value's that is used instead
    CFloatCondition::Compare m_compare = CFloatCondition::Compare::kLessOrEqual;   // +0x24
};

// For how long it has been there without one. vtable 0x006E3EF4
class CZetaTimeWithoutAttackingOnCurrentSurfaceCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0078CF20
    static void declare(Declare<CZetaTimeWithoutAttackingOnCurrentSurfaceCondition>& d);   // @ 0x0029C794
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029C844

    float m_seconds = 0;                             // +0x1C
    CFloatCondition::Compare m_compare = CFloatCondition::Compare::kLessOrEqual;   // +0x20
};

// vtable 0x006E2614
class CZetaChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0078CB4C
    static void declare(Declare<CZetaChaseTargetAction>&) {}         // @ 0x0028DF84
    const CClass* get_class() const override { return &s_class; }
};

// A place by chance on the floor or the ceiling, not where it is and not at the ends of its arena, into a value. vtable 0x006E3CDC
class CZetaStoreAttackInitPosInBlcAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0078CCF0
    static void declare(Declare<CZetaStoreAttackInitPosInBlcAction>& d);   // @ 0x0029B954
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0029B7A4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0029B94C

    StringId m_value{""};                            // +0x18
};

// Goes to the end of its arena that is farther from its target, and looks from there for it. vtable 0x006E2EC8
class CZetaWaitForTargetAction : public CBaseAction,         // +0x00
                                 public StepListener {       // +0x34, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x0078CE08
    static void declare(Declare<CZetaWaitForTargetAction>&) {}       // @ 0x00292BC0
    const CClass* get_class() const override { return &s_class; }
    ~CZetaWaitForTargetAction() override { listen_to(nullptr); }     // @ 0x00292C98
    void begin() override;                                           // @ 0x00292D18
    BehaviorStatus run(float delta) override;                        // @ 0x00292A4C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00292BBC
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x00292BE0
    void stepped(How how) override { if (how == How::kStopped) m_is_there = true; }   // @ 0x00292BC4

    Vector3 m_goal{0, 0, 0};                         // +0x18
    Vector3 m_looks{0, 0, 0};                        // +0x24, once it is there
    bool m_is_there = false;                         // +0x30
    ObjectRef m_moves;                               // +0x40, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};

// How an action that a node waits for stands.
enum class ZetaClimb : int32_t { kGoesOn, kDone, kFailed };

// Runs away from its target to the wall there, and up it, from the ceiling down it. vtable 0x006E2668
class CZetaClimbUpWallAction : public CBaseAction,           // +0x00
                               public ActionEndListener {    // +0x22C, there three words
 public:
    static constexpr uint32_t k3dsSize = 0x23C;
    static CClass s_class;   // @ 0x0078CC64
    static void declare(Declare<CZetaClimbUpWallAction>& d);         // @ 0x0028E62C
    const CClass* get_class() const override { return &s_class; }
    ~CZetaClimbUpWallAction() override { listen_to(nullptr); }
    void begin() override;                                           // @ 0x0028ED38
    BehaviorStatus run(float delta) override;                        // @ 0x0028DFF0
    BehaviorStatus abort() override;                                 // on the wall it goes on. @ 0x0028E08C
    void ends(BehaviorStatus how) override;                          // @ 0x0028ECAC
    bool action_ended(const Action& ended) override;                 // @ 0x0028EB34

    // The original has an object for each of them, +0x1C0 to +0x22B, and one that goes from one to the next, +0x18.
    enum class Does : int32_t { kNothing = 1, kRuns = 2, kClimbs = 3 };
    Does m_does = Does::kNothing;                    // +0x4C
    bool m_attacks_allowed = true;                   // +0x54, on the way
    bool m_were_allowed = true;                      // +0x55, before
    Vector3 m_from{0, 0, 0};                         // +0x58
    // +0x64 not kept, 12 bytes: how it was turned
    Vector3 m_look{0, 0, 0};                         // +0x70
    Vector3 m_foot{0, 0, 0};                         // +0x7C, where it leaves the ground
    Vector3 m_end{0, 0, 0};                          // +0x88, where it is on the wall
    // +0x98 to +0x1B7: how three of its actions move it, of which these are used
    float m_runs_x = 0;                              // +0xA8, in a second
    float m_climb_seconds = 0;                       // +0x158, that the action to the wall takes
    Vector3 m_climb_way{0, 0, 0};                    // +0x15C, and how far it carries it
    StringId m_name{""};                             // +0x1B8, that action
    ZetaClimb m_how = ZetaClimb::kGoesOn;            // +0x1BC
    ObjectRef m_listened;                            // +0x238, the animation part that tells it

 private:
    void listen_to(CAnimationComponent* animation);
    void start_to_run();                             // @ 0x0028E678
    bool is_at_foot(float delta) const;              // it looks the right way too. @ 0x0028EBBC
    void step_run(float delta);                      // @ 0x0028E4D0
    void start_to_climb();                           // @ 0x0028E0C8
};

// From a wall to the ground, or to the ceiling if its head is up. vtable 0x006E2E74
class CZetaClimbDownWallAction : public CBaseAction,         // +0x00
                                 public ActionEndListener {  // +0xA4
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x0078CBD8
    static void declare(Declare<CZetaClimbDownWallAction>&) {}       // @ 0x0029242C
    const CClass* get_class() const override { return &s_class; }
    ~CZetaClimbDownWallAction() override { listen_to(nullptr); }
    void begin() override;                                           // @ 0x002927F0
    BehaviorStatus run(float delta) override;                        // @ 0x00291DCC
    BehaviorStatus abort() override;                                 // while it is on the wall it goes on. @ 0x00291E68
    void ends(BehaviorStatus how) override;                          // @ 0x00292774
    bool action_ended(const Action& ended) override;                 // @ 0x0029255C

    enum class Does : int32_t { kNothing = 1, kClimbs = 2 };         // objects too, +0x5C to +0xA3
    Does m_does = Does::kNothing;                    // +0x4C
    StringId m_name{""};                             // +0x54, its action
    ZetaClimb m_how = ZetaClimb::kGoesOn;            // +0x58
    ObjectRef m_listened;                            // +0xB0

 private:
    void listen_to(CAnimationComponent* animation);
    void start();                                    // @ 0x00291F38
    void goes_on_ahead() const;                      // where it looks. @ 0x00292668
};

// Turns its head down or up on a wall, and comes to where it can leave that. vtable 0x006E2308
class CZetaTurnOnWallAction : public CBaseAction,            // +0x00
                              public ActionEndListener {     // +0xA4
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x0078CD7C
    static void declare(Declare<CZetaTurnOnWallAction>&) {}          // @ 0x0028C904
    const CClass* get_class() const override { return &s_class; }
    ~CZetaTurnOnWallAction() override { listen_to(nullptr); }
    void begin() override;                                           // @ 0x0028CB38
    BehaviorStatus run(float delta) override;                        // @ 0x0028C43C
    BehaviorStatus abort() override;                                 // as long as it turns it goes on. @ 0x0028C894
    void ends(BehaviorStatus how) override;                          // @ 0x0028CABC
    bool action_ended(const Action& ended) override;                 // @ 0x0028CA34

    enum class Does : int32_t { kNothing = 1, kTurns = 2 };          // objects too, +0x5C to +0xA3
    Does m_does = Does::kNothing;                    // +0x4C
    StringId m_name{""};                             // +0x54, its action
    ZetaClimb m_how = ZetaClimb::kGoesOn;            // +0x58
    ObjectRef m_listened;                            // +0xB0

 private:
    void listen_to(CAnimationComponent* animation);
    void start();                                    // @ 0x0028C46C
};

}  // namespace msr::game
