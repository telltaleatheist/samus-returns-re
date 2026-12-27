// Behavior trees: what a creature that walks or waits asks about its target. docs/ai.md.
#pragma once
#include "game/behavior/base_condition.h"

namespace msr::game {

// It touched its target in this step. vtable 0x006E3BC8
class CDoDamageToTargetRecievedCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007800B8
    static void declare(Declare<CDoDamageToTargetRecievedCondition>&) {}   // @ 0x0029B520
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029B524
};

// It is at an attack. vtable 0x006E0FF8
class CIsAttacking : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FAB4
    static void declare(Declare<CIsAttacking>&) {}                   // @ 0x0027A384
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027A388
};

// Its target is all inside the shape of its spawn point; always, where that has none. vtable 0x006E3DE0
class CIsTargetInsideSpawnPointShapeCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00780624
    static void declare(Declare<CIsTargetInsideSpawnPointShapeCondition>&) {}   // @ 0x0029C248
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029C24C, 0x0025B574
};

// vtable 0x006E28E4
class CIsTargetOnAirCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007806B0
    static void declare(Declare<CIsTargetOnAirCondition>&) {}        // @ 0x0028FEF0
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028FEF4
};

// Its target is on the side that it looks to, and nothing that stops the creature is between the two. vtable 0x006E2DBC
class CTargetDetectedCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0078096C
    static void declare(Declare<CTargetDetectedCondition>&) {}       // @ 0x00291598
    const CClass* get_class() const override { return &s_class; }
    // Left out: the places that an interpolation shows the two at (0x005E2FA0). @ 0x0029159C
    bool holds() const override;
};

}  // namespace msr::game
