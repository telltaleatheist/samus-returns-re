// The nodes of a Gamma Metroid's tree that ask how it is, and what it does on the ground. docs/gamma.md.
#pragma once
#include <cstdint>

#include "game/behavior/behaviors.h"

namespace msr::game {

// It is. vtable 0x006E276C
class CGammaIsFrozenCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007853CC
    static void declare(Declare<CGammaIsFrozenCondition>&) {}        // @ 0x0028F518
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028F51C
};

// vtable 0x006E2B9C
class CGammaWantsFleeCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00785458
    static void declare(Declare<CGammaWantsFleeCondition>&) {}       // @ 0x00290FD8
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00290FDC
};

// vtable 0x006E35EC
class CGammaWantsGotoValveCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007854E4
    static void declare(Declare<CGammaWantsGotoValveCondition>&) {}  // @ 0x00298CA8
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00298CAC
};

// The path along the ground is looked for once more. vtable 0x006E33EC
class CGenerateNavigablePathAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077DE0C
    static void declare(Declare<CGenerateNavigablePathAction>& d);   // @ 0x00297F84
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x00297F48
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00297F7C

    bool m_updates_look = true;                      // +0x18, nothing found reads it
};

// The next ones are what it does on the ground and in ice, which it can't yet be: they fail at once.

// Left out: how it goes after its target (0x00281FE8). vtable 0x006E19C4
class CChaseTargetAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0077D240
    static void declare(Declare<CChaseTargetAction>& d);             // @ 0x00282984
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float) override { return BehaviorStatus::kFailed; }
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028297C

    bool m_keeps_look = false;                       // +0x38, once it is there
    bool m_goes_anyway = false;                      // +0x39, even if it can't get to it
    float m_least = -1.0f;                           // +0x4C, how far from it, in place of its settings
    float m_most = -1.0f;                            // +0x50
    bool m_lets_jump_over = true;                    // +0x54
    float m_stands_before_end = 100.0f;              // +0x58
};

// Left out: that it climbs walls on the way (0x0028F168). vtable 0x006E2718
class CGammaChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0078519C
    static void declare(Declare<CGammaChaseTargetAction>&) {}        // @ 0x0028F4BC
    const CClass* get_class() const override { return &s_class; }
};

// Left out: how it flees from her while it is frozen (0x0027DCDC, 0x0027DA00). vtable 0x006E14F4
class CGammaFleeAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x00785228
    static void declare(Declare<CGammaFleeAction>&) {}               // @ 0x0027DCA8
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float) override { return BehaviorStatus::kFailed; }
};

// Left out: the way to a valve, of which there are none before the fourth area. vtable 0x006E20A4
class CGammaGotoValveAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x007852B4
    static void declare(Declare<CGammaGotoValveAction>&) {}          // @ 0x0028B1C0
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float) override { return BehaviorStatus::kFailed; }
};

// Left out: that the ice breaks (0x00294070). vtable 0x006E2FC8
class CGammaWantsUnfrozenAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00785340
    static void declare(Declare<CGammaWantsUnfrozenAction>&) {}      // @ 0x0029406C
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float) override { return BehaviorStatus::kSuccess; }   // @ 0x0029405C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }      // @ 0x00294064
};

}  // namespace msr::game
