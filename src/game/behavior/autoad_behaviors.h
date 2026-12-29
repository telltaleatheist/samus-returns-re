// The nodes of the autoad's behavior tree: whether it has detected Samus, for how long it hasn't seen her, and how it keeps after her. docs/ai.md, "The machines".
#pragma once
#include "game/behavior/behaviors.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006E29E8
class CAutoadSetTargetDetected : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077E024
    static void declare(Declare<CAutoadSetTargetDetected>& d);       // @ 0x00290498
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00290444
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00290490

    bool m_value = true;                             // +0x18
};

// It goes along its path to where Samus is nearest to that, and turns round when that is behind it. Near enough it stands, until she is farther off again. vtable 0x006E1970
class CAutoadStalkTarget : public CGotoAction,       // +0x00
                           public StepListener {     // +0x3C, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x0077E0B0
    static void declare(Declare<CAutoadStalkTarget>& d);             // @ 0x002819D4
    const CClass* get_class() const override { return &s_class; }
    CAutoadStalkTarget() = default;                                  // @ 0x00281E48
    ~CAutoadStalkTarget() override { listen_to(nullptr); }           // @ 0x00281EC0
    void begin() override;                                           // @ 0x00281C24
    BehaviorStatus run(float delta) override;                        // @ 0x002815C0
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x002819B4
    void ends(BehaviorStatus how) override;                          // it stands where it is. @ 0x00281AE0
    void stepped(How how) override { if (how == How::kStopped) m_stopped = true; }   // @ 0x002819BC

    bool m_looks_along = true;                       // +0x18, when it turns round
    bool m_stopped = false;                          // +0x19
    float m_side = 1.0f;                             // +0x1C
    StringId m_side_name{""};                        // +0x20, a value's that is used instead, and that knows of it when it turns round
    float m_goes = 1.0f;                             // +0x24, this time: 1 to the right, -1 to the left
    float m_stalks_within = 250.0f;                  // +0x28, it goes on until she is as near as that
    float m_waits_within = 350.0f;                   // +0x2C, and once it stands it does until she is farther off than this
    bool m_is_going = false;                         // +0x30
    // +0x34 not kept, 8 bytes: the squares of the two
    ObjectRef m_moves;                               // +0x48, the movement that tells it

 private:
    void listen_to(CEnemyMovement* moves);
};

// It has been off the screen for longer than that. vtable 0x006E301C
class CTimeNotInFrustumMoreThan : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077F884
    static void declare(Declare<CTimeNotInFrustumMoreThan>& d);      // @ 0x00294150
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00294180

    float m_seconds = 5.0f;                          // +0x1C
};

// The same for having no free line to her. vtable 0x006E22AC
class CTimeNotInLOSMoreThan : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077F910
    static void declare(Declare<CTimeNotInLOSMoreThan>& d);          // @ 0x0028C2E4
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028C314

    float m_seconds = 5.0f;                          // +0x1C
};

}  // namespace msr::game
