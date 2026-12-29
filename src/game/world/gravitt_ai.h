// The AI of a gravitt, which lies buried until Samus is near and then walks along the ground, and its attack with the claws. docs/attacks.md, "The gravitt's claws".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006DC1CC
class CCharClassGravittClawAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00786228
    static void declare(Declare<CCharClassGravittClawAttack>&) {}    // @ 0x003FDBE8
    const CClass* get_class() const override { return &s_class; }

    // +0x84 not kept, 4 bytes: nothing found reads or writes them
};

// Its action does it all. vtable 0x006D1AAC
class CGravittClawAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x007862B4
    static void declare(Declare<CGravittClawAttack>&) {}             // @ 0x00330440
    const CClass* get_class() const override { return &s_class; }

    // Only at a target within reach, and not while it turns. @ 0x005B0390
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;

    // +0x10 not kept, 32 bytes: its settings once more, and numbers that nothing found reads
};

// vtable 0x006DCDF8
class CCharClassGravittAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1B0;
    static CClass s_class;   // @ 0x00786340
    static void declare(Declare<CCharClassGravittAIComponent>& d);   // @ 0x0041206C
    const CClass* get_class() const override { return &s_class; }
    CCharClassGravittAIComponent() { m_follows = Follows::kGround; } // @ 0x0041200C
    void set_defaults() override;                                    // @ 0x00411F48
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x00411F68
    void add_attacks() override;                                     // @ 0x004120BC
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C4DF4

    float m_attack_distance = 280.0f;                // +0x124
    CCharClassGravittClawAttack m_claws;             // +0x128
};

// vtable 0x006D3984
class CGravittAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x90C;
    static CClass s_class;   // @ 0x007863CC
    static void declare(Declare<CGravittAIComponent>&) {}            // @ 0x0036830C
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0036845C
    HitResult met_hit(Hit& hit) override;                            // its shell keeps most off. @ 0x00368310

    // +0x8D8 not kept, 4 bytes: its settings once more
    CGravittClawAttack m_claws;                      // +0x8DC
};

// vtable 0x006DFDE8
class CCharClassGravittAdamantAIComponent : public CCharClassGravittAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1B0;
    static CClass s_class;   // @ 0x00786110
    static void declare(Declare<CCharClassGravittAdamantAIComponent>&) {}      // @ 0x00444348
    const CClass* get_class() const override { return &s_class; }
    // Its defaults and presets are the gravitt's again, written out once more. @ 0x00444234, 0x00444258
};

// vtable 0x006DB704
class CGravittAdamantAIComponent : public CGravittAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x90C;
    static CClass s_class;   // @ 0x0078619C
    static void declare(Declare<CGravittAdamantAIComponent>&) {}     // @ 0x003F3650
    const CClass* get_class() const override { return &s_class; }
    HitResult met_hit(Hit& hit) override;                            // it doesn't duck or turn; ice alone does no harm. @ 0x003F3654
};

}  // namespace msr::game
