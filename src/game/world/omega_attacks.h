// The attacks of an Omega Metroid from near by: its bite, its claws, its tail, and the leap that crushes her. docs/omega.md, "What it attacks with".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/animation_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006DA180
class CCharClassOmegaBiteAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x007883BC
    static void declare(Declare<CCharClassOmegaBiteAttack>&) {}      // @ 0x003D3B9C
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaBiteAttack() = default;                           // @ 0x003D3BA0

    // One of three that warn for different times, and not the one that it began with the last time. @ 0x005C0170
    StringId action(const CEntity& own) const override;

    // +0x84 not kept, 16 bytes: 9, 0, -1 and -1, which nothing found reads
    StringId m_longer{""};                           // +0x94
    StringId m_shorter{""};                          // +0x98
};

// vtable 0x006DA1A8
class CCharClassOmegaClawAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x00788448
    static void declare(Declare<CCharClassOmegaClawAttack>&) {}      // @ 0x003D3C94
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaClawAttack() = default;                           // @ 0x003D3C98
};

// vtable 0x006DF6B8
class CCharClassOmegaCrushingJumpAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x007884D4
    static void declare(Declare<CCharClassOmegaCrushingJumpAttack>&) {}   // @ 0x004390D4
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaCrushingJumpAttack() = default;                   // @ 0x004390D8
    StringId action(const CEntity& own) const override;              // by how far off she is to the side. @ 0x005C97D0

    StringId m_shorter{"attackcrushingjumpshorter"};     // +0x84
    StringId m_shortest{"attackcrushingjumpshortest"};   // +0x88
    float m_shorter_within = 1250;                   // +0x8C
    float m_shortest_within = 850;                   // +0x90
};

// vtable 0x006DA1D0
class CCharClassOmegaTailAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00788790
    static void declare(Declare<CCharClassOmegaTailAttack>&) {}      // @ 0x003D3D14
    const CClass* get_class() const override { return &s_class; }

    CCharClassOmegaTailAttack() = default;                           // @ 0x003D3D18
    // +0x84 not kept, 4 bytes: 0.3, which nothing found reads
};

// It bites only once its chest is open, unless a script asks for the bite. vtable 0x006CF920
class COmegaBiteAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0078881C
    static void declare(Declare<COmegaBiteAttack>&) {}               // @ 0x002F4C80
    const CClass* get_class() const override { return &s_class; }

    COmegaBiteAttack() = default;                                    // @ 0x002F4CBC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005AC1A0
    // +0x10 not kept, 4 bytes: its settings once more (0x002F4C84), as in the other three
};

// An attack of several strikes, an action for each: at the end of one it chooses the next.
class COmegaStrikes : public CAttack,                // +0x00
                      public ActionEndListener {     // +0x14, there three words
 public:
    ~COmegaStrikes() override;
    void begins() override;
    void ends() override;

    ObjectRef m_listened;                            // +0x20, the animation part that tells it

 private:
    void listen_to(CAnimationComponent* animation);
};

// Up to three strokes. vtable 0x006CF96C
class COmegaClawAttack : public COmegaStrikes {      // begins @ 0x002F526C, ends @ 0x002F5210
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x007888A8
    static void declare(Declare<COmegaClawAttack>&) {}               // @ 0x002F4D5C
    const CClass* get_class() const override { return &s_class; }

    COmegaClawAttack() = default;                                    // @ 0x002F5420
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005AC234
    // Goes on while she is ahead within 800 and there are more than 50 left of its path. The faster ones are for her while she can be hurt. @ 0x002F4D60
    bool action_ended(const Action& ended) override;
};

// vtable 0x006D98E0
class COmegaCrushingJumpAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x00788934
    static void declare(Declare<COmegaCrushingJumpAttack>&) {}       // @ 0x003C9660
    const CClass* get_class() const override { return &s_class; }

    COmegaCrushingJumpAttack() = default;                            // @ 0x003C969C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // not at a Spider Ball that clings to a wall or a ceiling. @ 0x005BF8C8
};

// One blow, or from its second time on two, if she is ahead within 1000 after the first. vtable 0x006CF9B8
class COmegaTailAttack : public COmegaStrikes {      // begins @ 0x002F580C
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x00788C7C
    static void declare(Declare<COmegaTailAttack>&) {}               // @ 0x002F55A4
    const CClass* get_class() const override { return &s_class; }

    COmegaTailAttack() = default;                                    // @ 0x002F59C0
    void ends() override;                                            // @ 0x002F5778
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005AC284
    bool action_ended(const Action& ended) override;                 // @ 0x002F55A8
};

}  // namespace msr::game
