// The nodes of an Omega Metroid's tree: it leaps back from a power bomb before that goes off. docs/omega.md.
#pragma once
#include "game/behavior/behaviors.h"

namespace msr::game {

// Samus's power bomb will reach it, and it is about to go off; the Omega has its shell, room enough behind it, and an action that may begin now. vtable 0x006E3A0C
class COmegaCanDodgePowerBombCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00788D94
    static void declare(Declare<COmegaCanDodgePowerBombCondition>&) {}   // @ 0x0029AF38
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029AF3C
};

// It begins the longer of its two leaps that there is room for. vtable 0x006E3180
class COmegaDodgePowerBombAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00788D08
    static void declare(Declare<COmegaDodgePowerBombAction>&) {}     // @ 0x002969F4
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00296824
};

}  // namespace msr::game
