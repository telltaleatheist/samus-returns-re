// The life part of the creatures that fight Samus: what a hit takes from them, how they show it, and how they die. docs/life.md, "The enemies".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/actor_class.h"
#include "game/world/life_component.h"

namespace msr {
class NamedValues;
}

namespace msr::game {

// vtable 0x006DCCFC
class CCharClassEnemyLifeComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x74;
    static CClass s_class;   // @ 0x00790A28
    static void declare(Declare<CCharClassEnemyLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float factor(uint32_t kinds) const;              // of all the kinds together. @ 0x005C4CE0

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
    bool m_dies_of_power_bombs = true;               // +0x60
    float m_flash_for = 0.15f;                       // +0x64, seconds
    float m_least_between_sounds = 0.1f;             // +0x68, seconds
    float m_most_between_sounds = 0.2f;              // +0x6C
    bool m_immune_effect = true;                     // +0x70, the one that all share in place of the plain flash
    bool m_never_turns = false;                      // +0x71, toward who hit it
};

// vtable 0x006D347C
class CEnemyLifeComponent : public CCharacterLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xF4;
    static CClass s_class;   // @ 0x0079AFC0
    static void declare(Declare<CEnemyLifeComponent>& d);            // @ 0x003639EC
    const CClass* get_class() const override { return &s_class; }

    CEnemyLifeComponent() = default;                                 // @ 0x00365634
    void pre_begin_play() override;                                  // @ 0x00363584
    void renew() override;                                           // @ 0x0036394C
    void step(float delta) override;                                 // @ 0x00364690
    HitResult hit(Hit& hit) override;                                // @ 0x003648F8
    void died(State before, const Hit* hit) override;                // @ 0x00363F30

    StringId m_hurt_back_action{""};                 // +0xC0, hit from behind
    StringId m_death_back_action{""};                // +0xC4
    StringId m_death_air_action{""};                 // +0xC8
    StringId m_death_air_back_action{""};            // +0xCC
    uint32_t m_died_of = 0;                          // +0xD0, the kinds of the hit
    bool m_died_specially = false;                   // +0xD4, while it charged at her, or of the Beam Burst or a melee hit
    bool m_died_charging = false;                    // +0xD5, its action had the tag "Crazy"
    float m_since_sound = -1.0f;                     // +0xD8, seconds since its script was last told to cry out; below 0: never
    float m_next_sound = 0;                          // +0xDC, as many until it is told again
    // +0xE0 not kept, 4 bytes: a handle to its part that freezes: frozen_of
    // +0xE4 not kept, 4 bytes: the same to its shield: shield_of
    // +0xE8 not kept, 4 bytes: its settings once more
    bool m_is_being_hit = false;                     // +0xEC, within hit()
    float m_flash_left = 0;                          // +0xF0, seconds

 private:
    HitResult take_hit(Hit& hit);                                    // in 0x003648F8
    const CCharClassEnemyLifeComponent* own() const;                 // null without settings of that class
    void take_from_ai();                                             // as much life as its AI's settings name. @ 0x005BABC8
    bool is_behind(float x) const;                                   // that place, by the side it looks to
    bool on_side_of(const CEntity* other) const;                     // both are of one side; in 0x003648F8
    void turn_to_who_hit(Hit& hit);                                  // and it will look there as it stands. vtable +0xB8. @ 0x00363B04
    void react(const Hit& hit);                                      // vtable +0x98. @ 0x003646FC
    void play_death(const Hit& hit);                                 // in 0x00363F30
    void show_stopped(const Hit& hit) const;                         // in 0x00363F30
    void show_block(NamedValues& tag);                               // in 0x003648F8
    void flash(const Hit& hit);                                      // vtable +0xC0, and it bleeds. @ 0x00363230
    void end_flash();                                                // @ 0x003635C4
    void show_flash(bool on);                                        // the same in both
};

}  // namespace msr::game
