// The nodes of behavior trees that ask how things are, and those that have the creature do something. docs/ai.md.
#pragma once
#include <string>
#include <utility>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/behavior/base_condition.h"
#include "game/world/ai_navigation.h"
#include "game/world/enemy_movement.h"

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

// vtable 0x006E40A8
class CIsFrozen : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FC58
    static void declare(Declare<CIsFrozen>& d);                      // @ 0x0029D684
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029D688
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

// The action of just that name plays, and isn't at its end. vtable 0x006E26BC
class CCurrentActionCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077EC94
    static void declare(Declare<CCurrentActionCondition>& d);        // @ 0x0028F050
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028F094

    StringId m_action{""};                           // +0x1C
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
    // Without that attack another counts, if m_takes_other: the one that the AI would choose. @ 0x00283610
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

// For a step, or for good: then the tree goes on beside it. vtable 0x006E14A0
class CDoNothingAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077D09C
    static void declare(Declare<CDoNothingAction>& d);               // @ 0x0027D324
    const CClass* get_class() const override { return &s_class; }
    void begin() override { m_next = m_waits_forever ? BehaviorStatus::kSuspended : m_waits ? BehaviorStatus::kRunning : BehaviorStatus::kSuccess; }   // @ 0x0027D38C
    BehaviorStatus run(float) override { return std::exchange(m_next, BehaviorStatus::kSuccess); }   // @ 0x0027D308

    bool m_waits = true;                             // +0x18
    bool m_waits_forever = false;                    // +0x19
    BehaviorStatus m_next = BehaviorStatus::kNone;   // +0x1A, how it is with it at its next step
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

// Waits longer or less long by chance. vtable 0x006E191C
class CWaitRandomAction : public CWaitAction {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0077EA08
    static void declare(Declare<CWaitRandomAction>& d);              // @ 0x002814D8
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028151C

    float m_by = 1.0f;                               // +0x2C, at most so many seconds
};

// Starts an action, its own or the one that a value names, and may wait for its end. vtable 0x006E12E4
class CSetAnimAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0077C75C
    static void declare(Declare<CSetAnimAction>& d);                 // @ 0x0027BE9C
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027C14C
    BehaviorStatus run(float delta) override;                        // @ 0x0027BD3C

    StringId m_action{""};                           // +0x18
    StringId m_action_name{""};                      // +0x1C, a value's that is used instead
    bool m_forced = false;                           // +0x20
    bool m_updates_model = false;                    // +0x21, at once; it isn't: CAnimationComponent::play
    bool m_waits_for_end = false;                    // +0x22
    bool m_waits_if_frozen = true;                   // +0x23, with m_waits_for_end
    int32_t m_least_suffix = -1;                     // +0x24, a number after the name, drawn from these two; below 0: none
    int32_t m_most_suffix = -1;                      // +0x28
    int32_t m_suffix = -1;                           // +0x2C, the last one that was drawn
    bool m_started = false;                          // +0x30
    bool m_goes_on_from = false;                     // +0x31, at the frame where the one before it is

 private:
    std::string asked() const;                       // the action's name, without the number
};

// Starts the action that ends another. vtable 0x006E186C
class CSetEndAnimAction : public CBaseAction {
 public:
    static CClass s_class;   // @ 0x0077C98C
    static void declare(Declare<CSetEndAnimAction>& d);              // @ 0x0028107C
    const CClass* get_class() const override { return &s_class; }
    void begin() override { m_started = false; }                     // @ 0x00281198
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

// vtable 0x006E3440
class CSetElectrifiedEndAnimAction : public CSetEndAnimAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077C900
    static void declare(Declare<CSetElectrifiedEndAnimAction>&) {}   // @ 0x0029808C
    const CClass* get_class() const override { return &s_class; }
    void set_defaults() override;                                    // by force, whatever is at play. @ 0x00297FEC
    const char* end_action() const override;                         // @ 0x00298068
    const char* allowed_by() const override { return "Allow Electrified End"; }   // @ 0x00298090
};

// vtable 0x006E1104
class CAttackAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0077CA98
    static void declare(Declare<CAttackAction>& d);                  // @ 0x0027A95C
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027AA68
    // It runs while the attack does, and fails when that couldn't begin, and gives up its turn. @ 0x0027A83C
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

    virtual const LevelPath* choose_path() const;    // vtable +0x50. @ 0x005A51AC
    virtual bool stays_on_path() const;              // or it may change at any time, not only after m_change_after. vtable +0x58. @ 0x005A5178

 protected:
    virtual void follow();                           // vtable +0x4C. @ 0x0027F2A4
};

// Goes from one end of its path along the ground to the other and back, or toward its target, while that is to be reached before the end. vtable 0x006E1D24
class CPatrolBlcPosAction : public CGotoAction,      // +0x00
                            public StepListener {    // +0x50, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x60;
    static CClass s_class;   // @ 0x0077D938
    static void declare(Declare<CPatrolBlcPosAction>& d);            // @ 0x00287BC8
    const CClass* get_class() const override { return &s_class; }
    CPatrolBlcPosAction() = default;                                 // @ 0x0028815C
    ~CPatrolBlcPosAction() override { listen_to(nullptr); }          // @ 0x00288224
    void begin() override;                                           // @ 0x00287FE4
    BehaviorStatus run(float delta) override;                        // @ 0x002876E0
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00287AF0
    void ends(BehaviorStatus how) override;                          // it stands and looks to its target. @ 0x00287E84
    void stepped(How how) override;                                  // stopped, it turns back. @ 0x00287AFC

    enum class Going : uint8_t { kUnknown = 0, kLeft = 1, kRight = 2, kTurns = 3 };   // the way that it goes; the last two mean: by how it looks

    bool m_looks_along = true;                       // +0x18
    Vector3 m_left_offset{0, 0, 0};                  // +0x1C, how far from its path's left end it turns back, as x and from where the path was to end
    StringId m_left_offset_name{""};                 // +0x28, a value's that is used instead
    Vector3 m_right_offset{0, 0, 0};                 // +0x2C
    StringId m_right_offset_name{""};                // +0x38
    float m_left_path_offset = -1.0f;                // +0x3C, nothing reads it, nor the one for the right
    StringId m_left_path_offset_name{""};            // +0x40, a value's: how far from the end; it goes before m_left_offset
    float m_right_path_offset = -1.0f;               // +0x44
    StringId m_right_path_offset_name{""};           // +0x48
    bool m_stopped = false;                          // +0x4C, since it last went forward
    Going m_going = Going::kUnknown;                 // +0x4D
    ObjectRef m_moves;                               // +0x5C, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
    float offset(const StringId& number, const Vector3& usual, const StringId& place, float most) const;
};

// Keeps where the creature is, or another one that a value names, among its AI's values. vtable 0x006E1FEC
class CStorePosInBlcAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077CE6C
    static void declare(Declare<CStorePosInBlcAction>& d);           // @ 0x0028ABE4
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0028AAAC
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028ABDC

    StringId m_value{""};                            // +0x18
    StringId m_entity_name{""};                      // +0x1C, of a value that has the other's name
};

// It was hit not long ago, whether that hurt it or not. vtable 0x006E10A8
class CWasImpacted : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077FFA0
    static void declare(Declare<CWasImpacted>& d);                   // @ 0x0027A634
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027A6C0

    float m_within = 1.0f;                           // +0x1C, seconds
    bool m_from_behind = false;                      // +0x20, and its target is behind it now, and it may turn
};

// It turns round to its target behind it if it was hit not long ago; over once the action for that plays. vtable 0x006E18C8
class CTurnWhenImpacted : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077E864
    static void declare(Declare<CTurnWhenImpacted>& d);              // @ 0x00281424
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00281240
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028141C

    float m_within = 1.0f;                           // +0x18, seconds
};

// The same once hits have hurt it so much, or its target was there to be reached for so long; then the damage is counted from 0. vtable 0x006E2F74
class CCheckDamageAndTurnAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0077E5A8
    static void declare(Declare<CCheckDamageAndTurnAction>& d);      // @ 0x00293EA4
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00293BA0
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00293E9C

    float m_damage = 0;                              // +0x18
    StringId m_damage_name{""};                      // +0x1C, a value's that is used instead
    float m_seconds = 1.0f;                          // +0x20
    StringId m_seconds_name{""};                     // +0x24
};

// Goes on for good: the attack that its AI chose ahead is let go once it may not begin any more, while none is at play. vtable 0x006E3598
class CCheckCancelAttackOrderAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077D010
    static void declare(Declare<CCheckCancelAttackOrderAction>& d);  // @ 0x00298C08
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00298AA4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00298C00

    bool m_minds_look = true;                        // +0x18, also once it doesn't look to its target
};

// It turns one of its creature's parts on or off. vtable 0x006E24BC
class CSetWantsEnabledAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077DFA4
    static void declare(Declare<CSetWantsEnabledAction>& d);         // @ 0x0028D5B4
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028D66C
    BehaviorStatus run(float) override { return m_how; }             // @ 0x0028D5A4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028D5AC

    bool m_on = true;                                // +0x18
    StringId m_part{""};                             // +0x1C
    BehaviorStatus m_how = BehaviorStatus::kFailed;  // +0x20
};

// Starts an action by the side from which the last hit came. vtable 0x006E23B8
class CSetAnimationForImpact : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0077C7E8
    static void declare(Declare<CSetAnimationForImpact>& d);         // @ 0x0028D0DC
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028D204
    BehaviorStatus run(float delta) override;                        // @ 0x0028D038
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028D0D4

    StringId m_front{""};                            // +0x18
    StringId m_back{""};                             // +0x1C
    StringId m_action{""};                           // +0x20, of these two
    bool m_waits_for_end = false;                    // +0x24
    bool m_waits_if_frozen = true;                   // +0x25, with that
    bool m_started = false;                          // +0x26
};
}  // namespace msr::game
