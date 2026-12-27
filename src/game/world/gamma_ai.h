// The AI of a Gamma Metroid. docs/gamma.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/math/matrix.h"
#include "game/world/ai_attack_component.h"
#include "game/world/alpha_ai.h"

namespace msr::game {

// Left out: its attacks (0x003E90C4). vtable 0x006DB1EC
class CCharClassGammaAIComponent : public CCharClassBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC38;
    static CClass s_class;   // @ 0x00785570
    static void declare(Declare<CCharClassGammaAIComponent>& d);     // @ 0x003E7A3C
    const CClass* get_class() const override { return &s_class; }

    void after_reading() override;                                   // @ 0x003E7A10
    void name_death_cameras() override;                              // @ 0x003E8D84
    void add_presets() override { m_presets += 3; }                  // @ 0x003E7988
    float preset_from(int32_t preset) const override { return preset == 1 ? 0.66f : preset == 2 ? 0.33f : 0.0f; }   // in 0x003E7988
    Bounds3 fight_box(const CEntity& own) const override { return with_margin(CCharClassBaseAlphaAIComponent::fight_box(own), own, m_fight_box); }   // @ 0x005C1EA4
    const DeathCameras& death_cameras(const CEntity& own) const override;   // @ 0x005C2008
    // On the ground alone, and the longer way round until Samus has the High Jump Boots. @ 0x005C1DF4
    StringId turn_action(const CEntity& own) const override;

    bool m_is_evolved = false;                       // +0x1C0
    float m_frozen_for = 10.0f;                      // +0x1C4, seconds
    float m_frozen_unreached_for = 5.0f;             // +0x1C8, while she hangs where it can't get
    float m_least_until_landing = 25.0f;             // +0x1CC, seconds of flying, as the next
    float m_most_until_landing = 35.0f;              // +0x1D0
    float m_least_until_takeoff = 15.0f;             // +0x1D4, seconds on the ground, if it made an attack there
    float m_most_until_takeoff = 20.0f;              // +0x1D8
    float m_least_more_until_takeoff = 5.0f;         // +0x1DC, and so many more if it made none
    float m_most_more_until_takeoff = 10.0f;         // +0x1E0
    float m_least_until_flight = 5.0f;               // +0x1E4, seconds that it is frozen before it flees
    float m_most_until_flight = 10.0f;               // +0x1E8
    float m_flees_of_damage = 50.0f;                 // +0x1EC, while it is frozen
    float m_flees_most = 2500.0f;                    // +0x1F0, how far
    int32_t m_flees_least_climbs = 1;                // +0x1F4
    int32_t m_flees_most_climbs = 3;                 // +0x1F8
    float m_thaws_for = 3.0f;                        // +0x1FC, seconds
    float m_thaws_for_fleeing = 5.0f;                // +0x200
    float m_thaws_for_held = 0.5f;                   // +0x204
    float m_thaws_on_ground_chance = 0.33f;          // +0x208
    float m_thaws_at_once_chance = 0.5f;             // +0x20C, instead of fleeing
    float m_least_pause_flying = 2.5f;               // +0x210, between attacks
    float m_most_pause_flying = 3.5f;                // +0x214
    float m_least_pause = 0.5f;                         // +0x218, on the ground
    float m_most_pause = 1.0f;                       // +0x21C
    float m_discharges_flying_for = 2.0f;            // +0x220
    float m_discharges_for = 2.0f;                   // +0x224
    float m_electrifies_for = 5.0f;                  // +0x228
    float m_ram_speed = 3900.0f;                     // +0x22C
    float m_ram_speeds_up = 2.0f;                    // +0x230
    float m_ram_crazy_for = 2.5f;                    // +0x234
    float m_ram_crazy_of_wall_for = 2.5f;            // +0x238
    // +0x23C not kept, 48 bytes: the names of its actions for climbing
    float m_climbs_up_from = 500.0f;                 // +0x26C, the wall
    float m_climbs_down_from = 125.0f;               // +0x270
    float m_stagger = 300.0f;                        // +0x274, how fast a super missile throws it back
    float m_death_impulse = 0;                  // +0x278
    // +0x27C not kept, 12 bytes: the names of its actions for turning
    DeathCameras m_air_death_cameras;                // +0x288
    float m_valve_distance = 300.0f;                 // +0x2B8
    float m_valve_waits_for = 10.0f;                 // +0x2BC
    // +0x2C0 not kept, 8 bytes: the names of its actions for going into a valve
    Vector3 m_fight_box{0, 0, 0};                    // +0x2C8
    StringId m_death_camera{""};                     // +0x2D4
    StringId m_air_death_camera{""};                 // +0x2D8
    StringId m_death_close_camera{""};               // +0x2DC
    float m_core_protected_on_ground = 1.0f;         // +0x2E0, seconds once it isn't frozen any more
    float m_core_protected_flying = 0.5f;            // +0x2E4
    float m_hit_speed_chance = 0;                    // +0x2E8, that a hit has it go faster for a time
    float m_hit_speed = 2.0f;                        // +0x2EC, so many times
    float m_hit_speed_for = 0.56f;                   // +0x2F0, seconds
    StringId m_hit_speed_curve{""};                  // +0x2F4
    float m_discharge_cone = 45.0f;                 // +0x2F8, degrees
    StringId m_pulse_damage{"fDamageGammaElectricPulse"};   // +0x2FC, a tunable number's name
    StringId m_pulse{"gammaelectricpulse"};          // +0x300, the actor
    StringId m_plasma_effect{""};                    // +0x304
    StringId m_missile_plasma_effect{""};            // +0x308
    float m_stagger_damage = 300.0f;                 // +0x30C, on the ground
    float m_stagger_pause = 8.0f;                    // +0x310, seconds
    // +0x314 not kept, 2340 bytes: two numbers that nothing found reads, and its attacks
};

// Left out until it can land: how it lands and takes off by itself (0x00311AC4, 0x00313794), climbs (0x0031111C) and staggers there (in 0x00314004); all that ice does to it (0x003107FC, 0x0030FCD0,
// 0x00310578, 0x003135B0); valves (0x00312E3C, 0x00313FC8), which come in later areas; what a Super Missile does (in 0x003141A8); what plasma keeps off, and that a hit
// has it go faster for a time, which its settings don't ask for (0x00313468); the lightning on its mouth and shell (0x00311EC4, 0x00312074); and its cries in its lair. vtable 0x006D0468
class CGammaAIComponent : public CBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1124;
    static CClass s_class;   // @ 0x00785828
    static void declare(Declare<CGammaAIComponent>& d);              // @ 0x0031198C
    const CClass* get_class() const override { return &s_class; }

    CGammaAIComponent() = default;                                   // @ 0x0031589C
    void renew() override;                                           // @ 0x00311614
    void begin_play() override;                                      // @ 0x00314EC8
    void step(float delta) override;                                 // the ground under it, and its path along that. @ 0x00313A94
    bool goes_by_motion_speed() const override;                      // while it flies. @ 0x005AE75C
    HitResult met_hit(Hit& hit) override;                            // @ 0x003141A8
    void died(const Hit& hit) override;                              // it is thrown away from her. @ 0x003138FC
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005AE7E4, 0x005AE7A0
    const Touch* ground_touch() const override;                      // while it flies what is under it. @ 0x005AE7A8

    void add_valve(const char*) {}                                   // one that it can hide in: not yet. @ 0x00313FC8

    bool m_is_frozen = false;                        // +0xCCC
    bool m_wants_to_flee = false;                    // +0xCEF
    bool m_wants_a_valve = false;                    // +0xCF0
    bool m_core_is_protected = false;                // +0xD84
    Touch m_ground;                                  // +0xDAC, under it while it flies
    Vector3 m_lair_tile{0, 0, 0};                    // +0xDFC, for the script of its lair, as the next
    StringId m_lair_callback{""};                    // +0xE08
    float m_arena_life = -1.0f;                      // +0xE14, it leaves its arena with that much; nothing ported asks

 private:
    const CCharClassGammaAIComponent& settings() const { return *static_cast<const CCharClassGammaAIComponent*>(own()); }
};

// vtable 0x006D5E9C
class CGammaAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x007858D4
    static void declare(Declare<CGammaAttackComponent>&) {}          // @ 0x00396EBC
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // its lightning goes through the Screw Attack. @ 0x00396EC0
};

}  // namespace msr::game
