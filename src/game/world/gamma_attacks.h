// What the attacks of a Gamma Metroid share, and the ones that take it to the ground, up to Samus over it, and back into the air. docs/gamma.md, "Between air and ground".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006D5C8C
class CCharClassGammaAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x007842D8
    static void declare(Declare<CCharClassGammaAttack>& d);          // @ 0x003956B0
    const CClass* get_class() const override { return &s_class; }

    bool m_minds_ice = true;                         // +0x84, it must be as the next one says
    bool m_frozen = true;                            // +0x85
    bool m_target_on_floor = false;                  // +0x86, one where it could land
    bool m_not_before_landing = true;                // +0x87, not once it wants to land, nor while its ice begins to break
    bool m_not_before_takeoff = true;                // +0x88, not once it wants to take off
};

// vtable 0x006DB258
class CCharClassGammaClimbAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x00784364
    static void declare(Declare<CCharClassGammaClimbAttack>&) {}     // @ 0x003EB96C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DCD48
class CCharClassGammaLandingAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x007847C4
    static void declare(Declare<CCharClassGammaLandingAttack>&) {}   // @ 0x00411790
    const CClass* get_class() const override { return &s_class; }

    float m_least_height = 200.0f;                   // +0x8C, over the ground where it would land
    float m_ends_from = 300.0f;                      // +0x90, so near to it
    StringId m_end_near{"attacklandingend200"};      // +0x94
    StringId m_end_far{"attacklandingend300"};       // +0x98
};

// vtable 0x006DCD70
class CCharClassGammaTakeOffAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x007848DC
    static void declare(Declare<CCharClassGammaTakeOffAttack>&) {}   // @ 0x00411894
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006CC474
class CGammaAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x007849F4
    static void declare(Declare<CGammaAttack>&) {}                   // @ 0x00271C20
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00271C24
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005A48A0

    const CCharClassGammaAttack* m_its_gamma = nullptr;   // +0x10, its settings, if they are such
};

// It climbs at Samus, who is over it. vtable 0x006D062C
class CGammaClimbAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00784B0C
    static void declare(Declare<CGammaClimbAttack>&) {}              // @ 0x00315E28
    const CClass* get_class() const override { return &s_class; }

    // Only where it can't get on by climbing, with her near by and as high as a wall over it. @ 0x005AE81C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    // +0x14 not kept, 4 bytes: its settings once more
};

// It comes down where it is, and is on the ground from then on. vtable 0x006D3778
class CGammaLandingAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00784F6C
    static void declare(Declare<CGammaLandingAttack>&) {}            // @ 0x00366C40
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00366D4C
    void begins() override;                                          // @ 0x00366CE0
    void step(float delta) override;                                 // near to the ground it plays its end. @ 0x00366C4C
    // Where it is turned to a side, flies to one, has free way and comes to a floor that is wide enough. @ 0x005B5E5C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;

    const CCharClassGammaLandingAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
    bool m_lands = false;                            // +0x18, its end plays

 private:
    bool is_near_ground(float* height) const;        // once its first action is over. @ 0x005B6474
};

// It flies up again, and is in the air from then on. vtable 0x006D37C4
class CGammaTakeOffAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00785084
    static void declare(Declare<CGammaTakeOffAttack>&) {}            // @ 0x00366E08
    const CClass* get_class() const override { return &s_class; }

    void begins() override;                                          // @ 0x00366E18
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B66C0
    // +0x14 not kept, 4 bytes: its settings once more
};

}  // namespace msr::game
