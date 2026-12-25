// The guns that Samus's gun part holds, and how they fire. The power beam's alone is ported. docs/shots.md, "Her guns".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/combat/shots.h"
#include "game/reflection/class.h"

namespace msr::game {

class CEntity;

// vtable 0x006E0600
class CGun : public CTypedObject {
 public:
    static CClass s_class;   // @ 0x0078FAA4
    static void declare(Declare<CGun>&) {}                           // @ 0x0051B294
    const CClass* get_class() const override { return &s_class; }

    bool is_owned() const;                           // she has the item it needs, or it needs none. @ 0x005CC004
    virtual void taken() { m_in_use = true; }        // vtable +0x58, less its sound. @ 0x0051B778
    virtual void put_away() { m_in_use = false; }    // vtable +0x5C. @ 0x0051AE08

    // What the fire button does to it. The gun part fires it when the answer is 1.
    virtual int pressed() { return 1; }              // vtable +0x24, as the power beam's. @ 0x0051B1E0
    virtual int let_go() { return 0; }               // vtable +0x28, the same. @ 0x0051B010
    virtual bool can_fire() const;                   // vtable +0x14, as the beams'. @ 0x005CC408
    virtual bool fire(const FireKind& how) = 0;      // vtable +0x18. Whether a shot left it, also one that ended at once
    virtual void fired();                            // vtable +0x1C. Left out: the muzzle's effects. @ 0x0051B698

    // +0x08 not kept, 4 bytes: its third text in the actor file
    CEntity* m_entity = nullptr;                     // +0x0C
    StringId m_name;                                 // +0x10
    StringId m_item;                                 // +0x14
    float m_between = 0;                             // +0x18, the seconds from one shot to the next
    // +0x1C not kept, 4 bytes: for the ability that fires in bursts
    float m_fired_at = 0;                            // +0x20, the game's time
    // +0x24 not kept, 5508 bytes: its effects and sounds, the charge's too, and whom it tells of a shot
    bool m_in_use = false;                           // +0x15A9

 protected:
    CGun() = default;                                // @ 0x0051B804
};

// vtable 0x006CBEC4. A group is what one choice of beam stands for; of a group's guns the one with the greatest rank that she has counts.
class CPrimaryGun : public CGun {
 public:
    static CClass s_class;   // @ 0x00790214
    static void declare(Declare<CPrimaryGun>&) {}                    // @ 0x0025435C
    const CClass* get_class() const override { return &s_class; }

    int32_t m_group = 0;                             // +0x15AC
    int32_t m_rank = 0;                              // +0x15B0

 protected:
    CPrimaryGun() = default;                         // @ 0x00254728
};

// vtable 0x006E0860
class CBeamGun : public CPrimaryGun {
 public:
    static CClass s_class;   // @ 0x0078F79C
    static void declare(Declare<CBeamGun>&) {}                       // @ 0x00594C68
    const CClass* get_class() const override { return &s_class; }

 protected:
    CBeamGun() = default;                            // @ 0x00594F10
};

// vtable 0x006CCD80
class CPowerBeamGun : public CBeamGun {
 public:
    static constexpr uint32_t k3dsSize = 0x15F0;
    static CClass s_class;   // @ 0x0078FFFC
    static void declare(Declare<CPowerBeamGun>&) {}                  // @ 0x002B07CC
    const CClass* get_class() const override { return &s_class; }

    bool fire(const FireKind& how) override;         // @ 0x002B07D0

    // +0x15B4 not kept, 60 bytes: how it fires three shots at once

 private:
    bool fire_one(const FireKind& how, const Vector3& muzzle, const Vector3& direction, uint8_t aims);   // @ 0x002B0A94
};

}  // namespace msr::game
