// The part of Samus that has her Aeion, which her abilities use up: how much, and how much she can have. docs/drops.md, "Aeion".
#pragma once
#include <cstdint>

#include "game/world/component.h"

namespace msr::game {

class CEntity;

// vtable 0x006D8AF0
class CSpecialEnergyComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    static CClass s_class;   // @ 0x007921A8
    static void declare(Declare<CSpecialEnergyComponent>& d);        // @ 0x003BC280
    const CClass* get_class() const override { return &s_class; }

    CSpecialEnergyComponent() = default;                             // @ 0x003BC0D4

    void pre_begin_play() override { take_from_items(); }            // @ 0x003BC148
    void renew() override;                                           // @ 0x003BC130
    void player_is_reset(Blackboard&) override { take_from_items(); }   // @ 0x003BC3F4

    void take_from_items();                                          // as much as her inventory has. @ 0x003BC14C
    void set_amount(float amount);                                   // from none to all. @ 0x00168724
    void add(float amount);                                          // @ 0x00168714
    bool use(float amount);                                          // whether she had any; the last is used up even if it is less. @ 0x003BC088
    bool fill();                                                     // @ 0x003BC3F8, 0x003BC410
    void set_most(float most);                                       // @ 0x005E68D4
    float most() const { return m_most; }                            // @ 0x005E68CC
    float amount() const { return m_amount; }                        // @ 0x005E68BC

    float m_most = -1.0f;                            // +0x30
    float m_amount = -1.0f;                          // +0x34
    bool m_locked = false;                           // +0x38, using it takes none
};

CSpecialEnergyComponent* aeion_of(const CEntity& player);            // null: she has no such part
CSpecialEnergyComponent* aeion_of_player();                          // of who plays now. @ 0x00144C58

}  // namespace msr::game
