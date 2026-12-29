// What the attacks of a Zeta Metroid share, its bite, and its leap over Samus. docs/zeta.md, "Its bite" and "Its leap".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/animation_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/zeta_movement.h"

namespace msr::game {

// vtable 0x006D4BA0
class CCharClassZetaAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C548
    static void declare(Declare<CCharClassZetaAttack>&) {}           // @ 0x003804FC
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaAttack() = default;                                // @ 0x00380500

    static constexpr uint32_t bit(CZetaMovement::Surface surface) { return 1u << uint32_t(surface); }
    static constexpr uint32_t bit(CZetaMovement::OnWall how) { return 1u << uint32_t(how); }
    uint32_t m_surfaces = 0;                         // +0x84, a bit for each that it may begin on
    uint32_t m_on_wall = 7;                          // +0x88, and for how it may stand on a wall
    bool m_counts = true;                            // +0x8C, among those after which it leaves the surface
    bool m_is_fire = false;                          // +0x8D
    bool m_is_burst = false;                         // +0x8E
};

// vtable 0x006D9310
class CCharClassZetaBiteAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x0078C28C
    static void declare(Declare<CCharClassZetaBiteAttack>&) {}       // @ 0x003C5C7C
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaBiteAttack() = default;                            // @ 0x003C5C80

    // One of three that warn for different times, and not the one that it began with the last time. @ 0x005BF2C0
    StringId action(const CEntity& own) const override;

    StringId m_longer{""};                           // +0x90
    StringId m_shorter{""};                          // +0x94
};

// vtable 0x006D9338
class CCharClassZetaJumpAttack : public CCharClassZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078C660
    static void declare(Declare<CCharClassZetaJumpAttack>&) {}       // @ 0x003C5D48
    const CClass* get_class() const override { return &s_class; }

    CCharClassZetaJumpAttack() = default;                            // @ 0x003C5D4C
};

// vtable 0x006CC06C
class CZetaAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0078C6EC
    static void declare(Declare<CZetaAttack>&) {}                    // @ 0x0025516C
    const CClass* get_class() const override { return &s_class; }

    CZetaAttack() = default;                                         // @ 0x002551A8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00255170
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only where its settings say. @ 0x005A00B0

    const CCharClassZetaAttack* m_its_zeta = nullptr;   // +0x10, its settings, if they are such

 protected:
    // She is where its head gets to her: near the floor of its arena or in the air for less than three seconds, but neither in a Space Jump nor hanging. @ 0x005A0280
    bool gets_to_her() const;
};

// vtable 0x006CEDF8
class CZetaBiteAttack : public CZetaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0078C778
    static void declare(Declare<CZetaBiteAttack>&) {}                // @ 0x002E37FC
    const CClass* get_class() const override { return &s_class; }

    CZetaBiteAttack() = default;                                     // @ 0x002E3838
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005AB4DC
    // +0x14 not kept, 4 bytes: its settings once more (0x002E3800)
};

// It jumps far ahead, over her if she comes at it, and then turns to her or runs on. vtable 0x006CEE44
class CZetaJumpAttack : public CZetaAttack,          // +0x00
                        public ActionEndListener {   // +0x18, there three words
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078CAC0
    static void declare(Declare<CZetaJumpAttack>&) {}                // @ 0x002E38D0
    const CClass* get_class() const override { return &s_class; }

    CZetaJumpAttack() = default;                                     // @ 0x002E3D78
    ~CZetaJumpAttack() override;                                     // @ 0x002E3E24
    void begins() override;                                          // @ 0x002E3B98
    // With room for it, and only if she doesn't get away from it. @ 0x005AB528
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    bool action_ended(const Action& ended) override;                 // @ 0x002E38D4

    // +0x14 not kept, 4 bytes: its settings once more (0x002E3D40)
    ObjectRef m_listened;                            // +0x24, the animation part that tells it

 private:
    void listen_to(CAnimationComponent* animation);
};

}  // namespace msr::game
