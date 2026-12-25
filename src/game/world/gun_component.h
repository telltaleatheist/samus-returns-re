// Samus's guns, as her actor file names them, and the one in use. Of them the power beam's alone is ported: the log names the others, and the
// calls about them do nothing. docs/shots.md, "Her guns" and "From the button to the shot".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/combat/guns.h"
#include "game/world/component.h"
#include "game/world/input_component.h"

namespace msr::game {

class CFireComponent;

// vtable 0x006CCC8C
class CGunComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x144;
    static CClass s_class;   // @ 0x0078FBA0
    static void declare(Declare<CGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CGunComponent() { m_hears.m_most = 20; }                         // @ 0x002AD938
    ~CGunComponent() override;                                       // @ 0x002ADBB0

    void prepare() override;                                         // hears her input part. @ 0x002A92B0
    void step(float delta) override;                                 // @ 0x002AC8D4

    void renew() override;                                           // @ 0x002A945C
    void begins_to_play(CEntity* before) override;                   // @ 0x002A9E9C, less the secondary guns
    void left(ScenarioEntities&) override { end_charge(); }          // @ 0x002ABAAC
    void player_is_reset(Blackboard& kept) override;                 // @ 0x002A7CAC, with 0x002AA184

    CGun* in_use() const { return m_gun; }           // the secondary one while that is chosen. @ 0x002A8AFC
    // To the first gun of a group, by its name. False when there is none, she doesn't have it, or it is in use already. @ 0x002AD648
    bool select(const StringId& name);
    bool uses_second() const { return !m_uses_first; }               // @ 0x0020A348
    // A jump begins: what her part "FIRE" would fire next isn't fired. @ 0x002AB1A0
    void fire_nothing();
    bool fires() const { return mA6 || mA8 > 0; }                    // inline at 0x003BA7A8

    // By name, from actor files and scripts. Those that only a gun which isn't ported needs say so in the log.
    void add_primary_gun(MemoryStream& given);                       // @ 0x002A874C, with 0x002A8368
    void add_secondary_gun(MemoryStream&);                           // @ 0x002A91D4
    void select_gun(MemoryStream& given);                                 // @ 0x002AD8C8
    void set_charge(MemoryStream&);                                  // @ 0x002AA934
    void set_boost(MemoryStream&);                                   // @ 0x002AAB5C
    void set_billboards(MemoryStream&);                              // @ 0x002ABC2C

    CFireComponent* m_fire = nullptr;                // +0x30, her part "FIRE", a handle in the original
    // +0x34 not kept, 16 bytes: whom it tells of a shot
    PlayerActionListener m_hears;                    // +0x44, "GUN_INPUT"
    std::vector<std::vector<std::unique_ptr<CPrimaryGun>>> m_groups;   // +0x6C, by the gun's group, the one that counts first
    // +0x84 not kept, 24 bytes: the secondary guns, missiles and the like
    CPrimaryGun* m_gun = nullptr;                    // +0x9C, the primary one in use
    // +0xA0 not kept, 4 bytes: the secondary one
    bool m_uses_first = true;                        // +0xA4, a primary gun, not a secondary one
    bool mA6 = false;                                // +0xA6, the animations are those of a shot's recoil
    float mA8 = 0;                                   // +0xA8, the same while it is above 0
    bool mAC = false;                                // +0xAC, a shot is kept for the next step: her action didn't let her fire. The free aim's animation comes at once, without passing over
    int32_t mB0 = 1;                                 // +0xB0, how it fires: FireKind; 2 with +0xC8 ends a spin, and with +0xDA keeps her from one
    bool mC8 = false;                                // +0xC8, with the stick pushed ahead she always aims ahead
    // +0xD8 not kept, 2 bytes: a charged shot that is forced, and the shot's bit 0x100
    bool mDA = false;                                // +0xDA, the fire button is held
    // +0xDC not kept, 104 bytes: nothing ported reads it

 private:
    void hear_input();                               // @ 0x002A7FE0
    void shoot(bool first);                          // the primary gun or the secondary one, if she may now. @ 0x002AC270
    void recoil(NamedValues& says);                  // her action says how. @ 0x002A9F5C
    void take(CPrimaryGun& gun);                     // vtable +0x94, less the displays and the sound. @ 0x002A9680
    void put_away_gun();                             // vtable +0x98, less a charge. @ 0x002AA838
    void use_strongest();                            // vtable +0x84: of the first group, the one that she has of the greatest rank. @ 0x002AC024
    // Left out: with the button held a charge begins or goes on, when `may` (the last part of 0x002A7FE0, and vtable +0x8C, 0x0034BD28).
    void hold_charge(bool /*may*/) {}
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
