// The attacks of an Omega Metroid with plasma: an arc, one along its front, and a stream. docs/omega.md, "Its plasma".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/init_selector_attack.h"

namespace msr::game {

class CLookAtPosControl;

// vtable 0x006DE3C0
class CCharClassOmegaPlasmaArcAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x00788560
    static void declare(Declare<CCharClassOmegaPlasmaArcAttack>&) {}   // @ 0x0042CAAC
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaPlasmaArcAttack() = default;                      // @ 0x0042CAB0

    StringId m_down{""};                             // +0xAC, the action in which the arc comes from above
    StringId m_up{""};                               // +0xB0, and from below
};

// vtable 0x006DF6E0
class CCharClassOmegaPlasmaStreamAttack : public CCharClassInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x00788678
    static void declare(Declare<CCharClassOmegaPlasmaStreamAttack>&) {}   // @ 0x00439210
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaPlasmaStreamAttack() = default;                   // @ 0x00439214

    float m_far = 550.0f;                            // +0xAC, farther off to the side than this she has to be in the air; below 0: she needn't
    StringId m_end{""};                              // +0xB0, the action when she leaves its arena
};

// vtable 0x006D6218
class COmegaPlasmaArcAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x007889C0
    static void declare(Declare<COmegaPlasmaArcAttack>&) {}          // @ 0x0039B104
    const CClass* get_class() const override { return &s_class; }

    COmegaPlasmaArcAttack() = default;                               // @ 0x0039B4A8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0039B470
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BB67C
    void begins() override;                                          // @ 0x0039B440
    // She got behind it: it turns its tail to her. Or she left its arena: it stops. @ 0x0039B2B4
    void step(float delta) override;
    // From above when she is near. Otherwise by chance, but never three times in a row the same. @ 0x0039B108
    void event_148() override;

    const CCharClassOmegaPlasmaArcAttack* m_its_arc = nullptr;   // +0x20
    enum class From : int8_t { kNone = -1, kAbove = 0, kBelow = 1 } m_from = From::kNone;   // +0x24. One at her when she is near counts as from below
    float m_behind_for = 0;                          // +0x28, seconds that she was behind it
    int32_t m_from_below = 0;                        // +0x2C, so many of the last ones in a row
    int32_t m_from_above = 0;                        // +0x30
};

// vtable 0x006D8514
class COmegaPlasmaFrontAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00788A4C
    static void declare(Declare<COmegaPlasmaFrontAttack>&) {}        // @ 0x003B85D8
    const CClass* get_class() const override { return &s_class; }

    COmegaPlasmaFrontAttack() = default;                             // @ 0x003B8A9C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BD180
    void begins() override;                                          // @ 0x003B8A38
    void step(float delta) override;                                 // as the arc's; plasma that is cut short bursts at its mouth. @ 0x003B85E4
};

// vtable 0x006D992C
class COmegaPlasmaStreamAttack : public CInitSelectorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x00788B64
    static void declare(Declare<COmegaPlasmaStreamAttack>&) {}       // @ 0x003C9720
    const CClass* get_class() const override { return &s_class; }

    COmegaPlasmaStreamAttack() = default;                            // @ 0x003C9C04
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003C9BCC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BF9B4
    void begins() override;                                          // @ 0x003C9BB4
    void ends() override;                                            // @ 0x003C9AC4
    void step(float delta) override;                                 // @ 0x003C9B40
    void event_148() override;                                       // its neck turns to where she is now, and the next time back. @ 0x003C9724
    void event_142() override;                                       // once more, and ahead of a Spider Ball that rolls along a wall or a ceiling. @ 0x003C9898

    bool m_looks = false;                            // +0x20
    const CCharClassOmegaPlasmaStreamAttack* m_its_stream = nullptr;   // +0x24

 private:
    CLookAtPosControl* neck() const;
};

}  // namespace msr::game
