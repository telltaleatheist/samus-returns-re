// The node of behavior trees that only the glowfly in the tunnels has. docs/ai.md, "The glowfly".
#pragma once
#include "game/behavior/base_condition.h"

namespace msr::game {

// It is at its hole, or past it. vtable 0x006E3C80
class CGlowflyShouldEnterBurrowCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F6E0
    static void declare(Declare<CGlowflyShouldEnterBurrowCondition>&) {}   // @ 0x0029B6F0
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029B6F4
};

}  // namespace msr::game
