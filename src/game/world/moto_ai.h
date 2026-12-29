// The AI of a moto, a beast that walks to and fro on the ground and charges at Samus, and of the stronger one of Area 4. docs/ai.md, "The moto".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/charge_attack.h"

namespace msr::game {

// vtable 0x006DA120
class CCharClassMotoAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1D8;
    static CClass s_class;   // @ 0x007882A4
    static void declare(Declare<CCharClassMotoAIComponent>& d);      // @ 0x003D3A78
    const CClass* get_class() const override { return &s_class; }
    CCharClassMotoAIComponent() { m_follows = Follows::kGround; }    // @ 0x003D3A18
    void set_defaults() override;                                    // @ 0x003D3614
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x003D3974
    void add_attacks() override;                                     // @ 0x003D362C
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C0114

    float m_near_after_push = 100.0f;                // +0x124, nearer than this it may charge soon after a blow pushed it, too
    CCharClassChargeAttack m_charge;                 // +0x128
};

// vtable 0x006CF7AC
class CMotoAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8F8;
    static CClass s_class;   // @ 0x00788330
    static void declare(Declare<CMotoAIComponent>&) {}               // @ 0x002F49C0
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x002F4BA8
    // From the front only what is strong gets through. @ 0x002F49C4
    HitResult met_hit(Hit& hit) override;

    // +0x8D8 not kept, 4 bytes: its settings once more
    CChargeAttack m_charge;                          // +0x8DC
};

// vtable 0x006DF658
class CCharClassMotoStrongerAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1E4;
    static CClass s_class;   // @ 0x0078818C
    static void declare(Declare<CCharClassMotoStrongerAIComponent>& d);   // @ 0x00438FC4
    const CClass* get_class() const override { return &s_class; }
    CCharClassMotoStrongerAIComponent() { m_follows = Follows::kGround; }   // @ 0x00438F54
    void set_defaults() override;                                    // @ 0x00438AD8
    void add_presets() override { ++m_presets; }                     // @ 0x00438EB0
    void add_attacks() override;                                     // @ 0x00438AF0
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C9774

    float m_near_after_push = 100.0f;                // +0x124, as a moto's
    CCharClassTripleChargeAttack m_charge;           // +0x128
};

// vtable 0x006D976C
class CMotoStrongerAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8FC;
    static CClass s_class;   // @ 0x00788218
    static void declare(Declare<CMotoStrongerAIComponent>&) {}       // @ 0x003C93A0
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003C9588
    HitResult met_hit(Hit& hit) override;                            // as a moto's, but for what counts as the front. @ 0x003C93A4

    // +0x8D8 not kept, 4 bytes: its settings once more
    CTripleChargeAttack m_charge;                    // +0x8DC
};

}  // namespace msr::game
