// An attack whose action carries the creature along the ground, and which begins only where that ends on its path. Several creatures' attacks are such. docs/attacks.md, "The hornoad's jump".
#pragma once
#include <cstdint>

#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006DE324
class CCharClassFinishInLimitsAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x0077BC6C
    static void declare(Declare<CCharClassFinishInLimitsAttack>&) {}           // @ 0x0042C7B4
    const CClass* get_class() const override { return &s_class; }

    // +0x84 not kept, 4 bytes: a flag, off at first, that nothing ported asks
    float m_past_end = 0;                            // +0x88, how far past the path's end it may carry
};

// vtable 0x006D5E4C
class CFinishInLimitsAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0077C158
    static void declare(Declare<CFinishInLimitsAttack>&) {}                    // @ 0x00396CCC
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x00396E14
    void step(float delta) override;                                           // it goes on to where it looks. @ 0x00396CD4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BAD7C
    // How far its action carries the creature. vtable +0x44. The original's goes by the action's own motion (0x005BAF10), and is never asked: only the
    // hornoad's jump is such an attack, which has its own, and the actions of its three jumps are all that it knows.
    virtual float carries() const { return -1.0f; }

    const CCharClassFinishInLimitsAttack* m_its_limits = nullptr;   // +0x10, its settings, if they are such

 private:
    bool ends_on_path() const;                                                 // @ 0x005BADA0
};

}  // namespace msr::game
