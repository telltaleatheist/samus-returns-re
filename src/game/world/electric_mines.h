// The attacks with which an Alpha Metroid leaves electric mines: some as it flies about, or a few in one pass over Samus. docs/alpha.md, "The mines".
#pragma once
#include <cstdint>

#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

class CBaseAlphaAIComponent;

// What Alphas and Gammas share. vtable 0x006E0114
class CCharClassBaseAlphaElectricMinesAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x00781794
    static void declare(Declare<CCharClassBaseAlphaElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCharClassBaseAlphaElectricMinesAttack() = default;              // @ 0x00448AC8

    float m_lasts = 9.0f;                            // +0x84, seconds
    float m_pause_chance = 0.0f;                     // +0x88, that it rests after it at all
    float m_again_after = -1.0f;                     // +0x8C, seconds after the same attack's end; 0 or less for any
    float m_again_if_pushed = -1.0f;                 // +0x90, but at once when a blow of hers pushed it no longer ago
    float m_how_much = 1.0f;                         // +0x94, of its speed, as it flies about
};

// vtable 0x006DF888
class CCharClassAlphaElectricMinesAttack : public CCharClassBaseAlphaElectricMinesAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x00781564
    static void declare(Declare<CCharClassAlphaElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCharClassAlphaElectricMinesAttack() = default;                  // @ 0x0043F0C0

    float m_ram_chance = 0.3f;                       // +0x98, that a ram may end it once half of its time is over
};

// vtable 0x006E02CC
class CCharClassAlphaSingleElectricMinesAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x0078167C
    static void declare(Declare<CCharClassAlphaSingleElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CCharClassAlphaSingleElectricMinesAttack() = default;            // @ 0x00517098

    float m_lasts = 3.0f;                            // +0x84, seconds, if it never comes near to her
    float m_near = 300.0f;                           // +0x88, how far ahead of it she is as it leaves them
};

// It flies about on its preset's paths for mines, and leaves one now and then. vtable 0x006DD924
class CBaseAlphaElectricMinesAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x007813C0
    static void declare(Declare<CBaseAlphaElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CBaseAlphaElectricMinesAttack() = default;                       // @ 0x0041D370
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0041D338
    void begins() override;                                          // @ 0x0041D1D8
    void step(float delta) override;                                 // @ 0x0041CF80
    void ends() override;                                            // @ 0x0041CE38
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C5920
    float pause_after(CEntity& own, int32_t preset) const override;  // @ 0x005C5A38

    float m_for = 0;                                 // +0x10, seconds
    const CCharClassBaseAlphaElectricMinesAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
};

// Left out: what it does in an arena of several layers, as those aren't ported. vtable 0x006D9CA4
class CAlphaElectricMinesAttack : public CBaseAlphaElectricMinesAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0078121C
    static void declare(Declare<CAlphaElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CAlphaElectricMinesAttack() = default;                           // @ 0x003CCA9C
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003CCA64
    void begins() override;                                          // @ 0x003CC9F8
    void step(float delta) override;                                 // @ 0x003CC6FC
    // Not for an Evolved one, nor too soon after its last attack if that was with mines too, nor while Samus hangs. Left out: that an interpolation part still turns it (0x005E2F40). @ 0x005BFDEC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;

    const CCharClassAlphaElectricMinesAttack* m_alphas = nullptr;    // +0x18, its settings, if they are such
    bool m_may_ram = false;                          // +0x1C
};

// It flies toward her, leaves up to three close together, and is done. Left out: as before. vtable 0x006DE818
class CAlphaSingleElectricMinesAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00781334
    static void declare(Declare<CAlphaSingleElectricMinesAttack>&) {}
    const CClass* get_class() const override { return &s_class; }

    CAlphaSingleElectricMinesAttack() = default;                     // @ 0x0042ED80
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0042ED48
    void begins() override;                                          // @ 0x0042EBF4
    void step(float delta) override;                                 // @ 0x00390E94
    void ends() override;                                            // @ 0x0042EAC4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // but for her hanging as the one before. @ 0x005C8348

    const CCharClassAlphaSingleElectricMinesAttack* m_its_own = nullptr;   // +0x10, its settings, if they are such
    float m_for = 0;                                 // +0x14, seconds
    float m_waits = 0;                               // +0x18, seconds left, after the last mine
    bool m_was_ahead = false;                        // +0x1C, it has looked to her side

 private:
    void end_and_attack(CBaseAlphaAIComponent& ai);  // the next attack comes at once. In 0x00390E94
};

}  // namespace msr::game
