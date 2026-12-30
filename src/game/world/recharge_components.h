// The two places that fill Samus up as she stands on their platform: one her missiles and the rest of her ammunition, one her energy. docs/smart-objects.md
#pragma once
#include "game/world/usable_component.h"

namespace msr::game {

// vtable 0x006D6AE4
class CAmmoRechargeComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x210;
    static CClass s_class;   // @ 0x00792610
    static void declare(Declare<CAmmoRechargeComponent>& d);         // @ 0x003A2348
    const CClass* get_class() const override { return &s_class; }

    CAmmoRechargeComponent() = default;                              // @ 0x003A22EC
    ~CAmmoRechargeComponent() override = default;                    // @ 0x003A2598

    bool can_be_used() const override;                               // while not all is full. @ 0x005BBBB4
    void player_uses_it() override;                                  // @ 0x003A2434

    StringId m_left_eye_effect{"eyeglowl"};          // +0x204, the entity's own
    StringId m_right_eye_effect{"eyeglowr"};         // +0x208
    StringId m_recharge_effect{"recharge"};          // +0x20C

 protected:
    void player_comes() override;                                    // @ 0x003A2404
    void use_begins() override { fill_ammunition(); }                // @ 0x002F99F8
};

// vtable 0x006D71A0
class CLifeRechargeComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x210;
    static CClass s_class;   // @ 0x00792828
    static void declare(Declare<CLifeRechargeComponent>& d);         // @ 0x003A7B98
    const CClass* get_class() const override { return &s_class; }

    CLifeRechargeComponent() = default;                              // @ 0x003A7B3C
    ~CLifeRechargeComponent() override = default;                    // @ 0x003A7DEC

    bool can_be_used() const override;                               // @ 0x005BC214
    void player_uses_it() override;                                  // @ 0x003A7C84

    StringId m_left_eye_effect{"eyeglowl"};          // +0x204
    StringId m_right_eye_effect{"eyeglowr"};         // +0x208
    StringId m_recharge_effect{"recharge"};          // +0x20C

 protected:
    void player_comes() override;                                    // @ 0x003A7C54
    void use_begins() override { fill_life(); }                      // @ 0x002F9B8C
};

}  // namespace msr::game
