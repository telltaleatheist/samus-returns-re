// What the attacks of a Gamma Metroid share, and the ones that take it to the ground, up to Samus over it, and back into the air. docs/gamma.md, "Between air and ground".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/moheek_ai.h"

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

// Of three actions that warn for different times, any but the one that it began with the last time. In 0x005C2074 and 0x005BF2C0
StringId one_that_warns(const StringId& last, const StringId& usual, const StringId& longer, const StringId& shorter);

// vtable 0x006DB280
class CCharClassGammaStingAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x00784850
    static void declare(Declare<CCharClassGammaStingAttack>&) {}     // @ 0x003EBA0C
    const CClass* get_class() const override { return &s_class; }

    // One of three that warn for different times, and not the one that it began with the last time. @ 0x005C2074
    StringId action(const CEntity& own) const override;

    float m_not_after_hold = 50.0f;                  // +0x8C, seconds since she let go of it
    StringId m_longer{""};                           // +0x90
    StringId m_shorter{""};                          // +0x94
};

// vtable 0x006E01D8
class CCharClassGammaUnblockeableStingAttack : public CCharClassGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x00784968
    static void declare(Declare<CCharClassGammaUnblockeableStingAttack>&) {}   // @ 0x00448FBC
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DE34C
class CCharClassGammaElectrifyAttack : public CCharClassElectrifyFloorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x007846AC
    static void declare(Declare<CCharClassGammaElectrifyAttack>&) {}   // @ 0x0042C864
    const CClass* get_class() const override { return &s_class; }

    StringId m_end{""};                              // +0x94, the action
    float m_lasts = 2.0f;                            // +0x98, seconds
    float m_not_before = 4.0f;                       // +0x9C, seconds since it came down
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

// It stings her, who is before it on the ground; she can strike back. vtable 0x006D0678
class CGammaStingAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00784FF8
    static void declare(Declare<CGammaStingAttack>&) {}              // @ 0x00315EF0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00315F04
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // not so soon after she held it, but frozen it may. @ 0x005AEA8C

    const CCharClassGammaStingAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
};

// The same, but she can't. vtable 0x006DDE68
class CGammaUnblockeableStingAttack : public CGammaAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00785110
    static void declare(Declare<CGammaUnblockeableStingAttack>&) {}   // @ 0x00420B9C
    const CClass* get_class() const override { return &s_class; }
    // +0x14 not kept, 4 bytes: its settings once more
};

// The floor that it stands on is electric for a time. vtable 0x006D5F4C
class CGammaElectrifyAttack : public CElectrifyFloorAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x00784E54
    static void declare(Declare<CGammaElectrifyAttack>&) {}          // @ 0x00396FC0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00397104
    void begins() override;                                          // @ 0x003970E0
    void step(float delta) override;                                 // it ends when its time is over, or with ice at once. @ 0x00396FDC
    void event_148() override;                                       // @ 0x00396FC4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only with her on that floor. @ 0x005BB040

    const CCharClassGammaElectrifyAttack* m_its_own = nullptr;   // +0x14, its settings, if they are such
    bool m_is_on = false;                            // +0x18
    float m_on_for = 0;                              // +0x1C, seconds
};

}  // namespace msr::game
