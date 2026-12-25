// Samus's gun, at rest: the fields that her aim and her animations read, as the constructors leave them. No guns are in it, nothing fills
// these fields, and the calls that would give her one are only named in the log. docs/movement.md, "Where she aims".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006CCC8C
class CGunComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x144;
    static CClass s_class;   // @ 0x0078FBA0
    static void declare(Declare<CGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CGunComponent();                                                 // @ 0x002AD938

    bool uses_second() const { return !m_uses_first; }               // @ 0x0020A348
    bool fires() const { return mA6 || mA8 > 0; }                    // inline at 0x003BA7A8

    // By name, from actor files and scripts. None is ported: each says so in the log.
    void add_primary_gun(MemoryStream&);                             // @ 0x002A874C
    void add_secondary_gun(MemoryStream&);                           // @ 0x002A91D4
    void select_gun(MemoryStream&);                                  // @ 0x002AD8C8
    void set_charge(MemoryStream&);                                  // @ 0x002AA934
    void set_boost(MemoryStream&);                                   // @ 0x002AAB5C
    void set_billboards(MemoryStream&);                              // @ 0x002ABC2C

    // +0x30 not kept, 116 bytes: the guns, primary and secondary, and those in use (+0x9C, +0xA0): there are none
    bool m_uses_first = true;                        // +0xA4, a primary gun, not a secondary one
    bool mA6 = false;                                // +0xA6, the animations are those of a shot's recoil
    float mA8 = 0;                                   // +0xA8, the same while it is above 0
    bool mAC = false;                                // +0xAC, the free aim's animation comes at once, without passing over
    int32_t mB0 = 0;                                 // +0xB0, 2 with +0xC8 ends a spin, and with +0xDA keeps her from one
    bool mC8 = false;                                // +0xC8, with the stick pushed ahead she always aims ahead
    bool mDA = false;                                // +0xDA
    // +0xDC not kept, 104 bytes: nothing ported reads it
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
