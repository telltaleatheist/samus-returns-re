// The nodes of Ridley's behavior tree that are his alone: how he goes after Samus. docs/ridley.md.
#pragma once
#include <cstdint>

#include "game/behavior/gamma_behaviors.h"

namespace msr::game {

class CAINavigationComponent;
class CEnemyMovement;
class CRidleyAIComponent;

// On foot, with nothing of its own. vtable 0x006E2D68
class CRidleyChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0078B0CC
    static void declare(Declare<CRidleyChaseTargetAction>&) {}       // @ 0x0029153C
    const CClass* get_class() const override { return &s_class; }
};

// In the air: high above the floor while she is on it, and else as high as she is; the faster the farther. vtable 0x006E37A8
class CRidleyFlyingChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0078B158
    static void declare(Declare<CRidleyFlyingChaseTargetAction>&) {}   // @ 0x00299D34
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00299734
    void ends(BehaviorStatus how) override;                          // @ 0x00299D38

 protected:
    void goes_on(CRidleyAIComponent& ai, const Vector3& there, CAINavigationComponent& navigation, CEnemyMovement& moves);   // in 0x00299734
};

}  // namespace msr::game
