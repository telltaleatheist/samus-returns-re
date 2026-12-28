// What a glowfly has of its own beside its AI: how the one in the tunnels moves, its animation, and how it freezes. docs/ai.md, "The glowfly".
#pragma once
#include <cstdint>

#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/frozen_component.h"

namespace msr::game {

// vtable 0x006DFA34
class CCharClassGlowflyMovementComponent : public CCharClassEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0xF0;
    static CClass s_class;   // @ 0x00785DD4
    static void declare(Declare<CCharClassGlowflyMovementComponent>& d);   // @ 0x0043F9D0
    const CClass* get_class() const override { return &s_class; }
    CCharClassGlowflyMovementComponent() = default;                  // @ 0x0043FA28

    StringId runs{"run"};                            // +0xEC, an action
};

// It walks on its platform, and runs elsewhere and after its target. vtable 0x006DA570
class CGlowflyMovementComponent : public CEnemyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x40C;
    static CClass s_class;   // @ 0x00785FF8
    static void declare(Declare<CGlowflyMovementComponent>& d);      // @ 0x003D84C0
    const CClass* get_class() const override { return &s_class; }
    CGlowflyMovementComponent() = default;                           // in 0x003D845C
    void begin_play() override;                                      // @ 0x003D85B8

    // +0x3E4 not kept, 36 bytes: its state for walking, in place of the usual one, with whether it is on a platform and the two actions (0x00397EA4, 0x00397D50)
    bool onward_first = true;                        // +0x408, which way it goes first; "SetGoingClockwise"

 protected:
    ActionAsked walking_action() override;                           // @ 0x00397CD8

 private:
    void set_onward_first(bool on) { onward_first = on; }            // @ 0x003D8588
};

// vtable 0x006DB67C
class CGlowflyAnimationComponent : public CAnimationComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x140;
    static CClass s_class;   // @ 0x00785EEC
    static void declare(Declare<CGlowflyAnimationComponent>& d);     // "SetDefaultLoop", which does what its ancestor's does. @ 0x003F3558, 0x003F3508
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006D8388
class CGlowflyFrozenComponent : public CFrozenComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x00785F6C
    static void declare(Declare<CGlowflyFrozenComponent>&) {}        // @ 0x003B758C
    const CClass* get_class() const override { return &s_class; }
    HitResult hit(Hit& hit) override;                                // not once it bursts. @ 0x003B7590
};

}  // namespace msr::game
