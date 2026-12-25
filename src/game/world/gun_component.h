// Samus's guns, as her actor file names them, and the one in use. Of them the power beam's alone is ported: the log names the others, and the
// calls about them do nothing. She doesn't fire yet. docs/shots.md, "Her guns".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/combat/guns.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006CCC8C
class CGunComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x144;
    static CClass s_class;   // @ 0x0078FBA0
    static void declare(Declare<CGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CGunComponent() = default;                                       // @ 0x002AD938

    void renew() override;                                           // @ 0x002A945C
    void begins_to_play(CEntity* before) override;                   // @ 0x002A9E9C, less the secondary guns
    void left(ScenarioEntities&) override { end_charge(); }          // @ 0x002ABAAC
    void player_is_reset(Blackboard& kept) override;                 // @ 0x002A7CAC, with 0x002AA184

    CGun* in_use() const { return m_gun; }           // the secondary one while that is chosen. @ 0x002A8AFC
    // To the first gun of a group, by its name. False when there is none, she doesn't have it, or it is in use already. @ 0x002AD648
    bool select(const StringId& name);
    bool uses_second() const { return !m_uses_first; }               // @ 0x0020A348
    bool fires() const { return mA6 || mA8 > 0; }                    // inline at 0x003BA7A8

    // By name, from actor files and scripts. Those that only a gun which isn't ported needs say so in the log.
    void add_primary_gun(MemoryStream& given);                       // @ 0x002A874C, with 0x002A8368
    void add_secondary_gun(MemoryStream&);                           // @ 0x002A91D4
    void select_gun(MemoryStream& given);                                 // @ 0x002AD8C8
    void set_charge(MemoryStream&);                                  // @ 0x002AA934
    void set_boost(MemoryStream&);                                   // @ 0x002AAB5C
    void set_billboards(MemoryStream&);                              // @ 0x002ABC2C

    // +0x30 not kept, 60 bytes: the part "FIRE" (0x002A92B0), and what it hears of the buttons
    std::vector<std::vector<std::unique_ptr<CPrimaryGun>>> m_groups;   // +0x6C, by the gun's group, the one that counts first
    // +0x84 not kept, 24 bytes: the secondary guns, missiles and the like
    CPrimaryGun* m_gun = nullptr;                    // +0x9C, the primary one in use
    // +0xA0 not kept, 4 bytes: the secondary one
    bool m_uses_first = true;                        // +0xA4, a primary gun, not a secondary one
    bool mA6 = false;                                // +0xA6, the animations are those of a shot's recoil
    float mA8 = 0;                                   // +0xA8, the same while it is above 0
    bool mAC = false;                                // +0xAC, the free aim's animation comes at once, without passing over
    int32_t mB0 = 1;                                 // +0xB0, how it fires: FireKind; 2 with +0xC8 ends a spin, and with +0xDA keeps her from one
    bool mC8 = false;                                // +0xC8, with the stick pushed ahead she always aims ahead
    bool mDA = false;                                // +0xDA
    // +0xDC not kept, 104 bytes: nothing ported reads it

 private:
    void take(CPrimaryGun& gun);                     // vtable +0x94, less the displays and the sound. @ 0x002A9680
    void put_away_gun();                             // vtable +0x98, less a charge. @ 0x002AA838
    void use_strongest();                            // vtable +0x84: of the first group, the one that she has of the greatest rank. @ 0x002AC024
    // Left out: the charge ends (0x002A7CE4), and a full one would be fired.
    void end_charge() {}
};

// vtable 0x006D28C0
class CSamusGunComponent : public CGunComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x178;
    static CClass s_class;   // @ 0x007902A0
    static void declare(Declare<CSamusGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    StringId m_spin_effect;                          // +0x144
    StringId m_screw_effect;                         // +0x14C
    // +0x150 not kept, 40 bytes: nothing ported reads it
};

}  // namespace msr::game
