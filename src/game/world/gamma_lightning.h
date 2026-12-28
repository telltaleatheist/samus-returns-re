// The attacks of a Gamma Metroid with lightning: its discharges, its pulse and its mines. docs/gamma.md, "Its lightning".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/electric_mines.h"
#include "game/world/gamma_attacks.h"

namespace msr::game {

class CLookAtPosControl;

// vtable 0x006E0344
class CCharClassGammaElectricDischargeAirAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x007843F0
    static void declare(Declare<CCharClassGammaElectricDischargeAirAttack>&) {}   // @ 0x00517248
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E0188
class CCharClassGammaElectricDischargeAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x0078447C
    static void declare(Declare<CCharClassGammaElectricDischargeAttack>&) {}   // @ 0x00448E84
    const CClass* get_class() const override { return &s_class; }

    StringId m_end{""};                              // +0x8C, the action
    float m_lasts = 2.0f;                            // +0x90, seconds
    float m_not_before = 0.0f;                       // +0x94, seconds since it came down
};

// vtable 0x006E05D8
class CCharClassGammaElectricDischargeTargetedAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x00784508
    static void declare(Declare<CCharClassGammaElectricDischargeTargetedAttack>&) {}   // @ 0x0051A730
    const CClass* get_class() const override { return &s_class; }

    StringId m_end{""};                              // +0x8C, the action; none: its first one ends by itself
    float m_lasts = 2.0f;                            // +0x90, seconds
    // +0x94 not kept, 4 bytes: a 0 that nothing found reads
    float m_least_hanging = -1.0f;                   // +0x98, how far off she must be at least while she hangs from the Grapple Beam; 0 or less: then it never does
};

// vtable 0x006DF9E4
class CCharClassGammaElectricMinesAttack : public CCharClassBaseAlphaElectricMinesAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x00784594
    static void declare(Declare<CCharClassGammaElectricMinesAttack>&) {}   // @ 0x0043F890
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E01B0
class CCharClassGammaGiantElectricMineAttack : public CCharClassBaseAlphaGiantElectricMineAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x00784738
    static void declare(Declare<CCharClassGammaGiantElectricMineAttack>&) {}   // @ 0x00448F4C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DFA0C
class CCharClassGammaElectricPulseAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00784620
    static void declare(Declare<CCharClassGammaElectricPulseAttack>&) {}   // @ 0x0043F928
    const CClass* get_class() const override { return &s_class; }

    CCharClassGammaElectricPulseAttack() = default;                  // @ 0x0043F92C

    float m_waits = 2.0f;                            // +0x84, seconds until it goes out
    float m_reach = 800.0f;                          // +0x88, how far
    float m_goes_out_for = 0.3f;                     // +0x8C, seconds
    bool m_looks_to_target = false;                  // +0x90
};

// In the air, at her under it to the side that it looks to. vtable 0x006DF328
class CGammaElectricDischargeAirAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00784B98
    static void declare(Declare<CGammaElectricDischargeAirAttack>&) {}   // @ 0x0043357C
    const CClass* get_class() const override { return &s_class; }

    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only while she stands still where it strikes. @ 0x005C8F78
    // +0x14 not kept, 4 bytes: its settings once more
};

// On the ground, straight ahead, for a time. vtable 0x006DDDD0
class CGammaElectricDischargeAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00784C24
    static void declare(Declare<CGammaElectricDischargeAttack>&) {}   // @ 0x00420978
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00420A14
    void begins() override;                                          // @ 0x004209F0
    void step(float delta) override;                                 // @ 0x0042098C
    void event_148() override { m_is_on = true; }                    // @ 0x0042097C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C60B4

    const CCharClassGammaElectricDischargeAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
    bool m_is_on = false;                            // +0x18
    float m_on_for = 0;                              // +0x1C, seconds
};

// At her in a Space Jump or on the Grapple Beam: its head turns to where she is. vtable 0x006E00A0
class CGammaElectricDischargeTargetedAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x00784CB0
    static void declare(Declare<CGammaElectricDischargeTargetedAttack>&) {}   // @ 0x00448604
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00448944
    void begins() override;                                          // @ 0x0044891C
    void step(float delta) override;                                 // @ 0x00448898
    void ends() override;                                            // @ 0x0044881C
    void event_148() override;                                       // first it looks, then it is on, then it looks no longer. @ 0x00448608
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005CAE74

    const CCharClassGammaElectricDischargeTargetedAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
    bool m_is_on = false;                            // +0x18
    float m_on_for = 0;                              // +0x1C, seconds
    bool m_looks = false;                            // +0x20

 private:
    CLookAtPosControl* neck() const;                 // null without one. Inline in both
    void look_at_her(const CEntity& her) const;
};

// The one that Alphas have too. vtable 0x006DA4D8
class CGammaElectricMinesAttack : public CBaseAlphaElectricMinesAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00784D3C
    static void declare(Declare<CGammaElectricMinesAttack>&) {}   // @ 0x003D80CC
    const CClass* get_class() const override { return &s_class; }

    // On one of its paths, with her over a floor of its lair; an evolved one never. @ 0x005C09D4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    // +0x18 not kept, 4 bytes: its settings once more
};

// As it flies along, an evolved one alone. vtable 0x006DDE1C
class CGammaGiantElectricMineAttack : public CBaseAlphaGiantElectricMineAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00784EE0
    static void declare(Declare<CGammaGiantElectricMineAttack>&) {}  // @ 0x00420ADC
    const CClass* get_class() const override { return &s_class; }

    // With her over the same floor of its lair or where the ground would be electric, and not in a Space Jump. @ 0x005C6110
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    // +0x18 not kept, 4 bytes: its settings once more
};

// It leaves a CGammaElectricPulse where it is. vtable 0x006DA524
class CGammaElectricPulseAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00784DC8
    static void declare(Declare<CGammaElectricPulseAttack>&) {}      // @ 0x003D818C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003D83F0
    void event_148() override;                                       // @ 0x003D8190
    // While none is out, she is within its reach and doesn't jump, but for a spin. @ 0x005C0B18
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;

    const CCharClassGammaElectricPulseAttack* m_its_own = nullptr;   // +0x10, its settings, if they are such
};

}  // namespace msr::game
