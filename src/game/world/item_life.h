// The life part of what isn't a creature: a thing that some weapons can hit. Doors and what lies in the level derive theirs from it. docs/life.md.
#pragma once
#include <cstdint>

#include "crt/arm_float.h"
#include "game/base/string_id.h"
#include "game/combat/damage_source.h"
#include "game/world/actor_class.h"
#include "game/world/life_component.h"

namespace msr::game {

// What all the kinds of a hit together multiply its damage by, by settings that have a number for each weapon.
template <class Settings>
float weapon_factor(const Settings& its, uint32_t kinds) {
    const struct { uint32_t kind; float factor; } rows[] = {   // in the order in which it multiplies
        {kPowerBeam, its.m_power_beam}, {kWaveBeam, its.m_wave_beam}, {kSpazerBeam, its.m_spazer_beam}, {kPlasmaBeam, its.m_plasma_beam},
        {kIceBeam, its.m_ice_beam}, {kChargeBeam, its.m_charge_beam}, {kWeaponBoost, its.m_weapon_boost}, {kMissile, its.m_missile},
        {kSuperMissile, its.m_super_missile}, {kBomb, its.m_bomb}, {kScrewAttack, its.m_screw_attack}, {kSpinAttack, its.m_spin_attack},
    };
    float all = 1.0f;
    for (const auto& row : rows)
        if (kinds & row.kind) all = row.kind == kPowerBeam ? row.factor : crt::canonical(row.factor * all);
    return all;
}

// What each weapon's damage is multiplied by. vtable 0x006DC354
class CCharClassItemLifeComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x60;
    static CClass s_class;   // @ 0x00790AA8
    static void declare(Declare<CCharClassItemLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float factor(uint32_t kinds) const;              // of all the kinds together. @ 0x005C3B68

    float m_power_beam = 1.0f;                       // +0x30
    float m_wave_beam = 1.0f;                        // +0x34
    float m_spazer_beam = 1.0f;                      // +0x38
    float m_plasma_beam = 1.0f;                      // +0x3C
    float m_ice_beam = 1.0f;                         // +0x40
    float m_charge_beam = 1.0f;                      // +0x44
    float m_weapon_boost = 1.0f;                     // +0x48
    float m_missile = 1.0f;                          // +0x4C
    float m_super_missile = 1.0f;                    // +0x50
    float m_bomb = 1.0f;                             // +0x54
    float m_screw_attack = 1.0f;                     // +0x58
    float m_spin_attack = 1.0f;                      // +0x5C
};

// Decides whether a thing goes when something hits it that can. In the original an object and its function.
class BreakRule {
 public:
    virtual ~BreakRule() = default;
    virtual bool breaks(Hit& hit) = 0;
};

// vtable 0x006D1F14
class CItemLifeComponent : public CLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC8;
    static CClass s_class;   // @ 0x00790ED0
    static void declare(Declare<CItemLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CItemLifeComponent() = default;                                  // @ 0x003351C4
    HitResult hit(Hit& hit) override;                                // @ 0x00334FFC
    virtual bool is_open_to(const Hit& hit) const;                   // vtable +0xAC, one of its kinds is what can hit it. @ 0x005B1744
    virtual bool breaks(Hit& hit);                                   // vtable +0xB0, its rule says so. @ 0x003349B0
    virtual void withstood(const Hit&) {}                            // vtable +0xB4. @ 0x00334DC4
    // What could never hit it goes through it: a missile can't, and it flies by itself.
    bool lets_all_by() const;                                        // inline at 0x00335164 and 0x00547658

    uint32_t m_open_to = 0;                          // +0xB4, a DamageSource for each
    BreakRule* m_rule = nullptr;                     // +0xB8; nothing ported sets it
    // +0xBC not kept, 4 bytes: the rule's function
    // +0xC0 not kept, 4 bytes: its settings once more
    StringId m_end_effect;                           // +0xC4

 private:
    void add_damage_source(const char* name);                        // @ 0x003349CC
};

}  // namespace msr::game
