// The nodes of behavior trees that ask how things are, and those that have the creature do something. docs/ai.md.
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/behavior/base_condition.h"
#include "game/world/ai_navigation.h"

namespace msr::game {

// The creature is. vtable 0x006E3F50
class CIsDead : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FB40
    static void declare(Declare<CIsDead>& d);                        // @ 0x0029C9C4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029C9C8
};

// vtable 0x006E1288
class CIsElectrified : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FBCC
    static void declare(Declare<CIsElectrified>& d);                 // @ 0x0027BC64
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027BC68
};

// vtable 0x006E0F9C
class CIsAIIgnored : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FA28
    static void declare(Declare<CIsAIIgnored>& d);                   // @ 0x0027A2F0
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027A2F4
};

// Its action has that tag. vtable 0x006E1EE0
class CHasTrackAtCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077ED14
    static void declare(Declare<CHasTrackAtCondition>& d);           // @ 0x0028A7F4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028A838

    StringId m_tag{""};                              // +0x1C
};

// It may begin that attack now. vtable 0x006E1B70
class CCanAttackCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0077EDA0
    static void declare(Declare<CCanAttackCondition>& d);            // @ 0x002834E4
    const CClass* get_class() const override { return &s_class; }
    // Left out: that without that attack another may be taken (m_takes_other, with 0x00256CC4). @ 0x00283610
    bool holds() const override;

    String m_attack{""};                             // +0x1C
    bool m_minds_turn = true;                        // +0x30
    bool m_any_distance = false;                     // +0x31
    bool m_takes_other = false;                      // +0x32
};

// vtable 0x006E0DF0
class CBaseAction : public CBehavior {
 public:
    static CClass s_class;   // @ 0x0077EA88
    static void declare(Declare<CBaseAction>& d);                    // @ 0x00279B24
    const CClass* get_class() const override { return &s_class; }
    // Most stop at once. @ 0x00279D84, 0x0027A0EC, 0x00281074
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }
};

// Stays where it is, for as long as it is on. vtable 0x006E0E44
class CIdleAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077DADC
    static void declare(Declare<CIdleAction>& d);                    // @ 0x00279D8C
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00279BA8

    bool m_looks_at_target = true;                   // +0x18, else to where it was told to look last
};

// vtable 0x006E0F48
class CWaitAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0077E97C
    static void declare(Declare<CWaitAction>& d);                    // @ 0x0027A0F4
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027A1C0
    BehaviorStatus run(float delta) override;                        // @ 0x0027A0B8

    float m_seconds = 1.0f;                          // +0x18
    StringId m_seconds_name{""};                     // +0x1C, a value's that is used instead
    float m_most = 0;                                // +0x20, so many this time
    float m_waited = 0;                              // +0x24
    bool m_at_least_a_step = false;                  // +0x28
    bool m_first = false;                            // +0x29
};

// Starts the action that ends another. vtable 0x006E186C
class CSetEndAnimAction : public CBaseAction {
 public:
    static CClass s_class;   // @ 0x0077C98C
    static void declare(Declare<CSetEndAnimAction>& d);              // @ 0x0028107C
    const CClass* get_class() const override { return &s_class; }
    void begin() override { m_started = false; }                     // @ 0x00281198
    // Left out: to wait for its end (m_waits_for_end, m_waits_if_frozen), and to begin it where the one before it is (m_goes_on_from).
    BehaviorStatus run(float delta) override;                        // @ 0x00280D88
    virtual const char* end_action() const = 0;                      // vtable +0x4C
    virtual const char* allowed_by() const = 0;                      // vtable +0x50: a tag that it waits for, which may name another action

    bool m_forced = false;                           // +0x18
    bool m_waits_for_end = false;                    // +0x19
    bool m_waits_if_frozen = true;                   // +0x1A
    bool m_started = false;                          // +0x1B
    bool m_goes_on_from = false;                     // +0x1C
};

// vtable 0x006E240C
class CSetCrazyEndAnimAction : public CSetEndAnimAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077C874
    static void declare(Declare<CSetCrazyEndAnimAction>& d);         // @ 0x0028D3E0
    const CClass* get_class() const override { return &s_class; }
    const char* end_action() const override;                         // @ 0x0028D3BC
    const char* allowed_by() const override { return "Allow Crazy End"; }   // @ 0x0028D3E4
};

// vtable 0x006E1104
class CAttackAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0077CA98
    static void declare(Declare<CAttackAction>& d);                  // @ 0x0027A95C
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027AA68
    // It runs while the attack does, and fails when that couldn't begin. Left out: that it then lets others have its turn (0x002744D4). @ 0x0027A83C
    BehaviorStatus run(float) override;
    BehaviorStatus abort() override;                                 // @ 0x0027A8E8

    String m_attack{""};                             // +0x18
    StringId m_attack_name{""};                      // +0x2C, a value's that is used instead
    bool m_ends_it_first = true;                     // +0x30, when it is aborted
    bool m_begun = false;                            // +0x31

 private:
    bool attacks() const;
};

// The binary has no vtable of its own for it.
class CGotoAction : public CBaseAction {
 public:
    static CClass s_class;   // @ 0x0077D4FC
    static void declare(Declare<CGotoAction>& d);                    // @ 0x00279B58
    const CClass* get_class() const override { return &s_class; }
};

// Goes along a path of its preset, and changes to a better one after a time, or once its target isn't over or under it. vtable 0x006E1704
// Not kept: that its movement asks it whether it may do something (+0x38, 12 bytes, and +0x44); it says yes (0x0027F094).
class CFollowPathAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0077D3E4
    static void declare(Declare<CFollowPathAction>& d);              // @ 0x0027F0A0
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027F570
    BehaviorStatus run(float delta) override;                        // @ 0x0027ED9C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027F08C
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x0027F3E8

    using PathType = PathOrder::Type;

    float m_change_after = 10.0f;                    // +0x18, seconds, to another of its paths
    float m_radius = 0;                              // +0x1C
    bool m_looks_to_first = true;                    // +0x20
    PathType m_type = PathType::kLoop;               // +0x24
    const LevelPath* m_path = nullptr;               // +0x28
    float m_time = 0;                                // +0x2C, seconds on that path
    float m_share = 0;                               // +0x30, of its speed
    bool m_begins_toward_player = false;             // +0x34
    bool m_ignores_collision = false;                // +0x35
    bool m_goes_on = false;                          // +0x36, on a path in front of it, as an action had it move that way

 private:
    void follow();                                   // vtable +0x4C. @ 0x0027F2A4
};

}  // namespace msr::game
