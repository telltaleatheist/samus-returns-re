// The nodes of a Gamma Metroid's tree that ask how it is, and what it does on the ground. docs/gamma.md.
#pragma once
#include <cstdint>

#include "game/behavior/behaviors.h"

namespace msr::game {

class CAttack;
class CGammaAIComponent;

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

// Goes along the ground to where its attack would have it, as near to its target as that says and no nearer, and stands there until the target is too far
// off or too near. vtable 0x006E19C4
class CChaseTargetAction : public CGotoAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0077D240
    static void declare(Declare<CChaseTargetAction>& d);             // @ 0x00282984
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00282D34
    BehaviorStatus run(float delta) override;                        // @ 0x00281FE8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028297C
    void ends(BehaviorStatus how) override;                          // it stands. @ 0x00282C7C

    float m_how_much = 0;                            // +0x18, of its speed
    Vector3 m_look{0, 0, 0};                         // +0x1C, where it is to look
    Vector3 m_goal{0, 0, 0};                         // +0x28
    float m_near = 50.0f;                            // +0x34, without an attack, or where it can't get to it
    bool m_keeps_look = false;                       // +0x38, once it is there
    bool m_goes_anyway = false;                      // +0x39, even if it can't get to it
    float m_time = 0;                                // +0x3C, seconds since it began to
    enum class Does : int32_t { kGoes = 1, kStands = 2, kTurns = 3 };
    Does m_does = Does::kStands;                     // +0x40
    float m_goes_least = -1.0f;                      // +0x44, how far from it now, from middle to middle; below 0 for any
    float m_goes_most = -1.0f;                       // +0x48
    float m_least = -1.0f;                           // +0x4C, how far from it, in place of its settings
    float m_most = -1.0f;                            // +0x50
    bool m_lets_jump_over = true;                    // +0x54
    float m_stands_before_end = 100.0f;              // +0x58

 private:
    void find_distances(CAIComponent& ai, const CAttack* attack);    // @ 0x00282B7C
    bool jumps_over(const CAIComponent& ai, const CEntity& target) const;   // in 0x00281FE8
};

// Climbs walls on the way. vtable 0x006E2718
class CGammaChaseTargetAction : public CChaseTargetAction {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x0078519C
    static void declare(Declare<CGammaChaseTargetAction>&) {}        // @ 0x0028F4BC
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x0028F168
};

// Goes away from its target, over walls, until it is far enough off and out of sight or can go no farther; there it thaws. vtable 0x006E14F4
class CGammaFleeAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x00785228
    static void declare(Declare<CGammaFleeAction>&) {}               // @ 0x0027DCA8
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0027DCDC
    BehaviorStatus run(float delta) override;                        // @ 0x0027DA00
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0027DA3C
    void ends(BehaviorStatus how) override;                          // @ 0x0027DCAC

    Vector3 m_from{0, 0, 0};                         // +0x18, where it began
    Vector3 m_way{0, 0, 0};                          // +0x24
    bool m_goes_on = true;                           // +0x30, no wall stopped it; nothing found reads it
    int32_t m_climbs = 0;                            // +0x34
    int32_t m_most_climbs = 0;                       // +0x38
    enum class Does : int32_t { kNothing = 1, kFlees = 2, kThaws = 3, kGoesBack = 4 };
    // The original has an object for each of them, +0x78 to +0x107, and one that goes from one to the next, +0x3C.
    Does m_does = Does::kNothing;                    // +0x70

 private:
    bool flee(CGammaAIComponent& ai);                // whether it is there. @ 0x0027D4F8
};

// Goes to the wall with the nearest valve, over walls on its way, and into it. Where nobody sees that it waits, for a time or until it is on the screen. vtable 0x006E20A4
class CGammaGotoValveAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x007852B4
    static void declare(Declare<CGammaGotoValveAction>&) {}          // @ 0x0028B1C0
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028B3A8
    BehaviorStatus run(float delta) override;                        // @ 0x0028ADD4
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028B1B8
    void ends(BehaviorStatus how) override;                          // one that waits is in it. @ 0x0028B2B8
    void happened(int16_t kind, NamedValues* arguments) override;    // of its action into the valve: 24, from here on it may wait. @ 0x0028B1C4

    bool m_waits = false;                            // +0x18
    float m_waited = 0;                              // +0x1C, seconds

 private:
    void hold(bool holds) const;                     // it and the valve
};

// The ice begins to break. vtable 0x006E2FC8
class CGammaWantsUnfrozenAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00785340
    static void declare(Declare<CGammaWantsUnfrozenAction>&) {}      // @ 0x0029406C
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x00294070
    BehaviorStatus run(float) override { return BehaviorStatus::kSuccess; }   // @ 0x0029405C
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }      // @ 0x00294064
};

}  // namespace msr::game
