// Ridley's attacks with his tail: he pricks, whirls it round him and sweeps the ground with it. docs/ridley.md, "His tail".
#pragma once
#include <cstdint>

#include "game/world/ridley_attacks.h"

namespace msr::game {

// vtable 0x006DFAEC
class CCharClassRidleyCircularTailAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078A320
    static void declare(Declare<CCharClassRidleyCircularTailAttack>&) {}   // @ 0x00441B04
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyCircularTailAttack() { m_hears_actions = true; }   // @ 0x00441B08

    float m_most_above = 300.0f;                     // +0x90, how high above him his target may be
    float m_least_above = -700.0f;                   // +0x94, and how far below him
    float m_not_down_for = 2.0f;                     // +0x98, seconds that he couldn't have come down
};

// vtable 0x006E031C
class CCharClassRidleyTailPricksAdvancedAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x0078A780
    static void declare(Declare<CCharClassRidleyTailPricksAdvancedAttack>&) {}   // @ 0x005171CC
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyTailPricksAdvancedAttack() = default;            // @ 0x005171D0

    float m_shock_wave_radius = 200.0f;              // +0x90. Nothing found reads it
};

// vtable 0x006DF1D0
class CCharClassRidleyTailPricksAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A80C
    static void declare(Declare<CCharClassRidleyTailPricksAttack>&) {}   // @ 0x00433058
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DEAF4
class CCharClassRidleyTailSweepAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x0078A898
    static void declare(Declare<CCharClassRidleyTailSweepAttack>&) {}   // @ 0x0043017C
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyTailSweepAttack() { m_hears_actions = true; }    // @ 0x00430180

    float m_stops_from_wall = 630.0f;                // +0x90
    float m_goes_past = 600.0f;                      // +0x94, his target
};

// For a target that is high up, or hangs on a wall as a ball. vtable 0x006DAAE4
class CRidleyCircularTailAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0078AA3C
    static void declare(Declare<CRidleyCircularTailAttack>&) {}      // @ 0x003E089C
    const CClass* get_class() const override { return &s_class; }

    CRidleyCircularTailAttack() = default;                           // @ 0x003E0990
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003E0958
    void event_148() override;                                       // he gives it up over a target that is near the ground. @ 0x003E08A0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C1510

    const CCharClassRidleyCircularTailAttack* m_its_circle = nullptr;   // +0x24, its settings, if they are such
    // +0x28 not kept, 4 bytes: 1 from its beginning on (0x003E0940), and nothing found reads it
};

// Pricks into the ground, the last with a wave that runs on ahead of him. vtable 0x006DEE04
class CRidleyTailPricksAdvancedAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078AE9C
    static void declare(Declare<CRidleyTailPricksAdvancedAttack>&) {}   // @ 0x0043153C
    const CClass* get_class() const override { return &s_class; }

    CRidleyTailPricksAdvancedAttack() = default;                     // @ 0x0043189C
    void event_148() override;                                       // the wave. @ 0x00431540
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005C8774
    void distances(int32_t preset, float* least, float* most) const override;      // nearer, but for a ball that rolls toward him. @ 0x005C88D0
    // +0x24 not kept, 4 bytes: its settings once more, here and in the next (0x00431864, 0x003BA6E8)
};

// vtable 0x006D88D0
class CRidleyTailPricksAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078AF28
    static void declare(Declare<CRidleyTailPricksAttack>&) {}        // @ 0x003BA6E4
    const CClass* get_class() const override { return &s_class; }

    CRidleyTailPricksAttack() = default;                             // @ 0x003BA720
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BD3A4
};

// He flies on low with his tail on the ground, until he is well past his target or near the wall. vtable 0x006D777C
class CRidleyTailSweepAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static CClass s_class;   // @ 0x0078AFB4
    static void declare(Declare<CRidleyTailSweepAttack>&) {}         // @ 0x003AF3B0
    const CClass* get_class() const override { return &s_class; }

    CRidleyTailSweepAttack() = default;                              // @ 0x003AF68C
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003AF654
    void begins() override;                                          // @ 0x003AF63C
    void step(float delta) override;                                 // @ 0x003AF4E8
    bool action_ended(const Action& ended) override;                 // from the wall he turns to his target. @ 0x003AF3B4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BCBCC
    void distances(int32_t, float* least, float* most) const override { *least = *most = 1400.0f; }   // @ 0x005BCC64

    const CCharClassRidleyTailSweepAttack* m_its_sweep = nullptr;    // +0x24, its settings, if they are such
    bool m_stops = false;                            // +0x28

 private:
    float to_wall() const;                                           // from him to the end of his room that he looks to. @ 0x005A89B8
};

}  // namespace msr::game
