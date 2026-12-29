// Attacks along the ground: a creature runs at Samus, and ends that with a blow, at a wall or by itself. docs/attacks.md, "The moto's charge" and "The stronger moto's charge".
#pragma once
#include <cstdint>

#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006D6E78
class CCharClassChargeAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xB0;
    static CClass s_class;   // @ 0x0077BB54
    static void declare(Declare<CCharClassChargeAttack>&) {}         // @ 0x003A4850
    const CClass* get_class() const override { return &s_class; }

    // Its actions: while it runs, and what ends that.
    StringId m_charge{""};                           // +0x84
    StringId m_end{""};                              // +0x88
    StringId m_hit{""};                              // +0x8C, once Samus is near
    StringId m_other_hit{""};                        // +0x90, where that has no room
    // +0x94 not kept, 4 bytes: a name that nothing found reads
    StringId m_wall{""};                             // +0x98, at the end of its path, before a wall
    float m_near = 250.0f;                           // +0x9C, how far off Samus may be for a hit, by left and right alone
    // +0xA0 not kept, 4 bytes: 300, which nothing found reads
    bool m_needs_room = false;                       // +0xA4, for its hit, as far as the next two say
    float m_room_above = 60.0f;                      // +0xA8
    float m_room_ahead = 100.0f;                     // +0xAC
};

// vtable 0x006CCB8C
class CChargeAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0077C040
    static void declare(Declare<CChargeAttack>&) {}                  // @ 0x002A5D14
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x002A647C
    void begins() override { m_is_ending = false; }                  // @ 0x002A6458
    void step(float delta) override;                                 // @ 0x002A5D1C
    // Not while it is seen from the front, as when it turns, nor at a target out of its reach. @ 0x005A8564
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void was_stopped();                                              // its movement was. @ 0x002A64B4

    const CCharClassChargeAttack* m_its_charge = nullptr;   // +0x10
    // +0x14 not kept, 4 bytes: the x at which it began, which nothing found reads
    bool m_is_ending = false;                        // +0x18, one of the other actions was started

 private:
    bool ends_with(const StringId& action);          // whether it could be started
    void look_for_target();
};

// Of one that turns round for more. vtable 0x006DD014
class CCharClassTripleChargeAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xBC;
    static CClass s_class;   // @ 0x0077BFB4
    static void declare(Declare<CCharClassTripleChargeAttack>&) {}   // @ 0x00413738
    const CClass* get_class() const override { return &s_class; }

    // Its actions: as a CCharClassChargeAttack's, and two more.
    StringId m_charge{""};                           // +0x84
    StringId m_end{""};                              // +0x88
    StringId m_hit{""};                              // +0x8C
    StringId m_other_hit{""};                        // +0x90
    // +0x94 not kept, 4 bytes: a name that nothing found reads
    StringId m_wall{""};                             // +0x98
    StringId m_turn{""};                             // +0x9C, once it ran past Samus, the first two times
    StringId m_to_walk{""};                          // +0xA0, the third time: that is the end
    // +0xA4 not kept, 8 bytes: 250 and 300, which nothing found reads
    bool m_needs_room = false;                       // +0xAC, for its hit
    float m_room_above = 60.0f;                      // +0xB0
    float m_room_ahead = 100.0f;                     // +0xB4
    float m_past = 1.5f;                             // +0xB8, how far it runs past her
};

// vtable 0x006D456C
class CTripleChargeAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077C644
    static void declare(Declare<CTripleChargeAttack>&) {}            // @ 0x00370EC8
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003714AC
    void begins() override { m_is_ending = false, m_turned = 0; }    // @ 0x00371484
    void step(float delta) override;                                 // @ 0x00370ED0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // as a charge. @ 0x005B70B0
    void was_stopped();                                              // its movement was, and that counts also while it ends. @ 0x003714E4

    const CCharClassTripleChargeAttack* m_its_charge = nullptr;   // +0x10
    // +0x14 not kept, 4 bytes: the x at which it began, which nothing found reads
    bool m_is_ending = false;                        // +0x18
    uint32_t m_turned = 0;                           // +0x1C, times

 private:
    bool ends_with(const StringId& action);
    void look_for_target(bool touches);              // `touches`: her, or she is as near as that
    void hit();                                      // @ 0x00370BE0
};

}  // namespace msr::game
