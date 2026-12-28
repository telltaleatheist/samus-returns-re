// The nodes of behavior trees that send a creature to a place: beside its target, or to one that its AI remembers. docs/ai.md.
#pragma once
#include "game/behavior/behaviors.h"

namespace msr::game {

// Goes to its target, or so far to the side of it. Once it is there it stands, until it is farther off again. vtable 0x006E17BC
class CGotoTargetAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x68;
    static CClass s_class;   // @ 0x0077D8AC
    static void declare(Declare<CGotoTargetAction>& d);              // @ 0x002805CC
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00280A74
    BehaviorStatus run(float delta) override;                        // @ 0x002802C8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x002805C4
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x00280958

    bool m_looks_along = true;                       // +0x18
    Vector3 m_offset{0, 0, 0};                       // +0x1C, from the target, on the side that it comes from
    StringId m_offset_name{""};                      // +0x28, a value's that is added
    bool m_keeps_off = true;                         // +0x2C, at least as far as the two are wide
    BehaviorStatus m_when_there = BehaviorStatus::kSuccess;   // +0x2D
    float m_stays_within = 200.0f;                   // +0x30, once it is there
    float m_there_within = 10.0f;                    // +0x34
    bool m_keeps_x = false;                          // +0x38
    bool m_keeps_y = true;                           // +0x39
    float m_speed = 1.0f;                            // +0x3C, times its settings'
    bool m_is_there = false;                         // +0x40
    Vector3 m_to_side{0, 0, 0};                      // +0x44, the two offsets
    Vector3 m_from_target{0, 0, 0};                  // +0x50, this time
    Vector3 m_was_at{0, 0, 0};                       // +0x5C, at its last step
};

// Goes back to the point that made it, level with where it is, and stands there. vtable 0x006E20F8
class CGotoSpawnPointAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0077D820
    static void declare(Declare<CGotoSpawnPointAction>& d);          // @ 0x0028B6B4
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // it looks to its target as it goes. @ 0x0028B83C
    BehaviorStatus run(float delta) override;                        // @ 0x0028B4A4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028B6AC
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x0028B7A0

    bool m_looks_along = true;                       // +0x18, which nothing reads
    BehaviorStatus m_when_there = BehaviorStatus::kSuccess;   // +0x19
    float m_stays_within = 200.0f;                   // +0x1C, once it is there
    float m_there_within = 10.0f;                    // +0x20
    bool m_is_there = false;                         // +0x24
    Vector3 m_was_at{0, 0, 0};                       // +0x28, at its last step
};

// Goes to a place that a value has. Fails when something stops it. vtable 0x006E1768
class CGotoBlcPosAction : public CGotoAction,        // +0x00
                          public StepListener {      // +0x44, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x54;
    static CClass s_class;   // @ 0x0077D57C
    static void declare(Declare<CGotoBlcPosAction>& d);              // @ 0x0027FC80
    const CClass* get_class() const override { return &s_class; }
    CGotoBlcPosAction() = default;                                   // @ 0x00280144
    ~CGotoBlcPosAction() override { listen_to(nullptr); }            // @ 0x002801F0
    void begin() override;                                           // @ 0x0027FFCC
    BehaviorStatus run(float delta) override;                        // @ 0x0027F9A4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027FC60
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x0027FE98
    void stepped(How how) override { if (how == How::kStopped) m_stopped = true; }   // @ 0x0027FC68

    bool m_looks = true;                             // +0x18
    StringId m_place{""};                            // +0x1C, a value's
    float m_there_within = 25.0f;                    // +0x20
    Vector3 m_offset{0, 0, 0};                       // +0x24
    StringId m_offset_name{""};                      // +0x30, a value's that is added
    bool m_looks_to_player = false;                  // +0x34, not where it goes
    float m_speed = 1.0f;                            // +0x38, a share of it
    StringId m_speed_name{""};                       // +0x3C, a value's that is used instead
    bool m_stopped = false;                          // +0x40
    ObjectRef m_moves;                               // +0x50, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};

}  // namespace msr::game
