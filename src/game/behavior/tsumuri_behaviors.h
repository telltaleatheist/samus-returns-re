// The nodes of a tsumuri's tree that ask for its trail, and the one that turns a creature to given angles. docs/ai.md, "The tsumuri".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/behavior/behaviors.h"

namespace msr::game {

// It has those angles at once; one that isn't set stays. vtable 0x006E1AC8
class CSetRotationAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0077DF24
    static void declare(Declare<CSetRotationAction>& d);             // @ 0x00283154
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0028307C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028314C

    bool m_sets_x = true;                            // +0x18
    bool m_sets_y = true;                            // +0x19
    bool m_sets_z = true;                            // +0x1A
    float m_x = 0;                                   // +0x1C, in radians
    float m_y = 0;                                   // +0x20
    float m_z = 0;                                   // +0x24
};

// It may leave a trail from now on. Left out: the attack that it asks, ACID_DROOL, so the answer is no. vtable 0x006E2A90
class CCanDoAcidDroolCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0077F5C8
    static void declare(Declare<CCanDoAcidDroolCondition>& d);       // @ 0x00290778
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override { return false; }                    // @ 0x002907F8

    bool m_value = false;                            // +0x1B; nothing found reads it, as the next
    String m_value_name{""};                         // +0x1C
};

// The trail that it would leave has room on its path. Left out as above. vtable 0x006E3900
class CIsAcidDroolInsidePathCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F76C
    static void declare(Declare<CIsAcidDroolInsidePathCondition>&) {}   // @ 0x0029AC4C
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override { return false; }                    // @ 0x0029AC50
};

}  // namespace msr::game
