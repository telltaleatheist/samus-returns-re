// The nodes of behavior trees that the bosses alone have. docs/alpha.md, "The tree".
#pragma once
#include "game/behavior/base_condition.h"
#include "game/behavior/behaviors.h"

namespace msr::game {

// It is within the shape that its spawn point has for it. vtable 0x006E3B18
class CIsInsideSpawnPointShapeCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F174
    static void declare(Declare<CIsInsideSpawnPointShapeCondition>&) {}        // @ 0x0029B398
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // a boss as it was at its last step. @ 0x0029B39C
};

// Its fight has begun. vtable 0x006E1F3C
class CIsInCombatCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077F0E8
    static void declare(Declare<CIsInCombatCondition>&) {}           // @ 0x0028A8FC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028A900
};

// The player holds it, or it her. vtable 0x006E4104
class CIsInGrab : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FD70
    static void declare(Declare<CIsInGrab>&) {}                      // @ 0x0029D704
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override ;                                     // @ 0x0029D708
};

// The Grapple Beam pulls it, or what came of that isn't over. vtable 0x006E0E98
class CIsGrappled : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077FCE4
    static void declare(Declare<CIsGrappled>&) {}                    // @ 0x00279E34
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00279E38
};

// Along one of the paths that it has for when it doesn't fight, any of them. vtable 0x006E2040
class CFollowIdlePathAction : public CFollowPathAction {
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x0077D2CC
    static void declare(Declare<CFollowIdlePathAction>&) {}          // @ 0x0028AD04
    const CClass* get_class() const override { return &s_class; }
    CFollowIdlePathAction() = default;                               // in 0x0028ACC4
    ~CFollowIdlePathAction() override = default;                     // @ 0x0028AD08
    const LevelPath* choose_path() const override;                   // @ 0x005A54CC
    bool stays_on_path() const override { return true; }             // @ 0x005A54C4
};

// Its arena has several layers. vtable 0x006E3ABC
class CAlphaHasMultiLayerArenaCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00781938
    static void declare(Declare<CAlphaHasMultiLayerArenaCondition>&) {}        // @ 0x0029B2F8
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029B2FC
};

// Goes on until it is to be in another of those layers, and fails then. vtable 0x006E3A68
class CAlphaCheckMultiLayerChangeAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007818AC
    static void declare(Declare<CAlphaCheckMultiLayerChangeAction>&) {}        // @ 0x0029B260
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0029B264
    BehaviorStatus run(float) override;                              // @ 0x0029B1F8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }       // @ 0x0029B258

    int32_t m_layer = -1;                            // +0x18, that it began in
};

}  // namespace msr::game
