// The AI of a Gamma Metroid. docs/gamma.md.
#pragma once
#include <bit>
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/math/matrix.h"
#include "game/world/ai_attack_component.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/gamma_attacks.h"
#include "game/world/gamma_lightning.h"

namespace msr::game {

// vtable 0x006DB1EC
class CCharClassGammaAIComponent : public CCharClassBaseAlphaAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xC38;
    static CClass s_class;   // @ 0x00785570
    static void declare(Declare<CCharClassGammaAIComponent>& d);     // @ 0x003E7A3C
    float hit_speed() const { return m_hit_speed; }                                   // @ 0x005E735C
    void set_hit_speed(float times) { m_hit_speed = std::bit_cast<int32_t>(times) < 0x3F800000 ? 1.0f : times; }   // never slower than it was. @ 0x005E7364
    const CClass* get_class() const override { return &s_class; }

    void set_defaults() override;                                    // in the constructor. @ 0x003EB270
    void after_reading() override;                                   // @ 0x003E7A10
    void name_death_cameras() override;                              // @ 0x003E8D84
    void add_presets() override { m_presets += 3; }                  // @ 0x003E7988
    void add_attacks() override;                                     // @ 0x003E90C4, with those that it calls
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
    // +0x23C not kept, 48 bytes: the names of its actions for climbing, which are the same for all (gamma_climb.cpp)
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
    float m_pulse_early = 5.0f;                      // +0x314, seconds since its last attack; until then a pulse on the ground needs her where it can get, as the next
    float m_spins_for = 5.0f;                        // +0x318, seconds of her Space Jumps from which on it aims its lightning
    CCharClassAerialRammingAttack m_ram;             // +0x31C
    CCharClassGammaElectricDischargeAirAttack m_discharge_air;   // +0x408
    CCharClassGammaElectricDischargeTargetedAttack m_aimed_discharge_air;   // +0x494
    CCharClassGammaStingAttack m_sting;              // +0x530
    CCharClassGammaUnblockeableStingAttack m_unblockable_sting;   // +0x5C8
    CCharClassGammaElectricDischargeAttack m_discharge;   // +0x654
    CCharClassGammaElectricDischargeTargetedAttack m_aimed_discharge;   // +0x6EC
    CCharClassGammaElectrifyAttack m_electrify;      // +0x788
    CCharClassGammaElectricPulseAttack m_pulse_attack;   // +0x828
    CCharClassGammaElectricPulseAttack m_pulse_air;  // +0x8BC
    CCharClassGammaElectricMinesAttack m_mines_attack;   // +0x950
    CCharClassGammaGiantElectricMineAttack m_giant_mine;   // +0x9E8
    CCharClassGammaClimbAttack m_climb_attack;       // +0xA84
    CCharClassGammaLandingAttack m_landing;          // +0xB10
    CCharClassGammaTakeOffAttack m_takeoff;          // +0xBAC
};

// It is in the air or on the ground, its movement's state: LANDING and TAKEOFF take it from one to the other, each after a time. On the ground an ice beam at its core freezes it.
// In a lair it can only be heard, until a certain block there is uncovered: then the level's script lets it out.
// A few go into a valve in the wall when they have lost enough of their life, or time is up, and come out of one in another cave (arenas.h).
// vtable 0x006D0468
class CGammaAIComponent : public CBaseAlphaAIComponent,           // +0x000
                          public ActionEndListener {               // +0xE1C, four words there: itself, its function and whom it asked
 public:
    static constexpr uint32_t k3dsSize = 0x1124;
    static CClass s_class;   // @ 0x00785828
    static void declare(Declare<CGammaAIComponent>& d);              // @ 0x0031198C
    const CClass* get_class() const override { return &s_class; }

    CGammaAIComponent() = default;                                   // @ 0x0031589C
    void renew() override;                                           // @ 0x00311614
    void begin_play() override;                                      // @ 0x00314EC8
    void turned_off() override;                                      // without lightning. @ 0x0030FA4C
    void put_away() override;                                        // @ 0x0031192C
    bool action_ended(const Action& ended) override;                 // it is in the valve. @ 0x00311D4C
    bool may_change_path() const override { return m_speed.m_now == m_speed.m_wanted; }   // @ 0x005ADA48
    void step(float delta) override;                                 // the ground under it, and its path along that. @ 0x00313A94
    bool goes_by_motion_speed() const override;                      // while it flies. @ 0x005AE75C
    HitResult met_hit(Hit& hit) override;                            // @ 0x003141A8
    void died(const Hit& hit) override;                              // it is thrown away from her. @ 0x003138FC
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005AE7A0
    bool may_be_held_by(const Hit& hit) const override;              // any that touched a collider of its. @ 0x005AE7E4
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00315498
    void block_was_uncovered(const Block& block) override;           // the one that hides its lair. @ 0x00311068
    void was_hurt(const Hit& hit) override;                          // an ice beam may freeze it, and enough of all has it stagger on the ground. @ 0x00314004
    void hold_ends() override;                                       // it flies off, or flees and thaws. @ 0x00315800
    bool may_attack() const override { return m1A0 && !m_protects_core && m_core_protected_for <= 0; }   // @ 0x00311020
    void attack_begun(const CAttack& attack) override;               // @ 0x00310C78
    void attack_ended(const CAttack* attack) override;               // @ 0x0030FC30
    void movement_changed() override;                                // @ 0x003130E8
    void happened(int16_t kind, NamedValues* arguments) override;    // of an action: 27, its core is protected for a time. @ 0x00311DBC
    float speed_factor() const override { return m_speed.m_now * m_speed_factor; }   // @ 0x005AE788
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // to land or to take off comes before all others, then the aimed lightning, and none of them twice in a row. @ 0x00312BE8
    const Touch* ground_touch() const override;                      // while it flies what is under it. @ 0x005AE7A8

    // Valves, docs/gamma.md.
    void add_valve(const char* name);                                // one of the level's that it can flee into. @ 0x00313FC8, 0x00313E38
    void choose_valve(bool one);                                     // the nearest that it can get to, unless it has one; or none, and for a time it wants none. @ 0x00310CCC
    void went_in();                                                  // it is gone, and its fight goes on in another cave. @ 0x0030FF0C
    CEntity* valve() const { return m_valve.get(); }
    float arena_life() const { return m_arena_life; }                // @ 0x005E5808
    void set_arena_life(float life);                                 // it comes with that much. @ 0x005E5814

    // How a wall on its way stands to it.
    enum class Climb : int32_t {
        kNothing = 0,
        kLooksAway = 1,
        kClimbs = 2,                                 // it has begun to
        kAtWall = 3,                                 // that it can't climb
        kTooNear = 4,
        kNotYet = 5,
        kNotYetAtWall = 6,
        kCannot = 7,                                 // nothing found says it
    };
    // Whether it can climb what is before it that way, which m_climb keeps, and it begins to where it stands right for it. `off`: how far it still is
    // from there, unchanged without a wall. @ 0x0031111C, 0x00313124
    Climb climb(const Vector3& way, float* off);
    Climb climb_into_valve(float* off);              // at the wall with the valve that it has chosen; kNothing if it is far from there. @ 0x00311130

    float free_way(float side) const;                // how far its path goes on that way, or how near a wall there is. In 0x0027D4F8
    const CCharClassGammaAIComponent& settings() const { return *static_cast<const CCharClassGammaAIComponent*>(own()); }

    // It wants to land or to take off and nothing else is asked of it, or its ice begins to break. Inline in the attacks
    bool is_about_to_change() const { return m_begins_to_thaw || (m_forced_attack.empty() && (m_wants_to_land || m_wants_to_take_off)); }

    // Parts of step().
    void cry_in_lair(float delta);                   // in 0x00313A94
    void step_mouth();                               // lightning between its fangs, for as long as its action says. @ 0x00311EC4
    void step_shell(float delta);                    // and on its shell, which comes and goes. @ 0x00312074
    void step_wants_valve(float delta);              // whether, and why. @ 0x00312E3C
    void step_until_landing(float delta);            // @ 0x00311AC4
    void step_until_takeoff(float delta);            // @ 0x00313794
    void step_until_flight(float delta);             // while it is frozen: whether it flees. @ 0x003135B0
    void step_ice(float delta, bool was_touched);    // how long it stays so, and its end. @ 0x00310578
    void step_speed(float delta);                    // @ 0x00313468
    HitResult answer_to(Hit& hit);                   // in 0x003141A8
    void thrown_by_super_missile(const Hit& hit);    // in 0x003141A8

    void takes_off() { thaw(true); }                 // it is in the air from now on. @ 0x0030FCC4
    void freeze();                                   // @ 0x003107FC
    void thaw_in(float seconds, bool on_ground);     // unless it thaws already. Inline in 0x003135B0, 0x00294070 and more

    float m_frozen_left = 0;                         // +0xCC8, seconds
    bool m_is_frozen = false;                        // +0xCCC
    float m_thaws_in = 0;                            // +0xCD0, seconds
    bool m_thaws_on_ground = false;                  // +0xCD4, for sure
    // +0xCD8 not kept, 4 bytes: the number of the material that ice colors
    float m_own_color[4]{0, 0, 0, 0};                // +0xCDC, of that without ice
    bool m_begins_to_thaw = false;                   // +0xCEC, and will show it
    bool m_wants_to_land = false;                    // +0xCED
    bool m_wants_to_take_off = false;                // +0xCEE
    bool m_wants_to_flee = false;                    // +0xCEF
    bool m_wants_a_valve = false;                    // +0xCF0
    enum class ValveReason : uint8_t { kNone, kLife, kTime };
    ValveReason m_valve_reason = ValveReason::kNone; // +0xCF1, once it has one it keeps it
    float m_landing_in = -1.0f;                      // +0xCF4, seconds; below 0: not drawn yet, as the next
    float m_takeoff_in = -1.0f;                      // +0xCF8
    float m_takeoff_at_last_in = -1.0f;              // +0xCFC, after those, without an attack
    float m_flight_in = -1.0f;                       // +0xD00
    float m_no_valve_for = 0;                        // +0xD04, seconds
    int32_t m_ground_attacks = 0;                    // +0xD08, since it is there
    int32_t m_air_attacks = 0;                       // +0xD0C
    float m_frozen_damage = 0;                       // +0xD10
    bool m_was_climbing = false;                     // +0xD14
    bool m_sees_target = false;                      // +0xD15
    float m_sees_for = 0;                            // +0xD18, seconds
    float m_sees_not_for = 0;                        // +0xD1C
    bool m_target_over_floor = false;                // +0xD20, one of the level's for it, as the next
    float m_target_over_for = 0;                     // +0xD24, seconds
    float m_target_not_over_for = 0;                 // +0xD28
    float m_same_floor_for = 0;                      // +0xD2C, both of them over one
    Climb m_climb = Climb::kNothing;                 // +0xD30
    EntityHandle m_valve;                            // +0xD34, the one that it goes to
    std::vector<EntityHandle> m_valves;              // +0xD38, a count and room for 16
    bool m_ignores_time = false;                     // +0xD7C, the time was the reason before: then it no longer is
    bool m_is_in_valve = false;                      // +0xD7D
    EntityHandle m_pulse_out;                        // +0xD80, a CGammaElectricPulse's
    bool m_core_is_protected = false;                // +0xD84
    float m_core_protected_for = 0;                  // +0xD88, seconds left
    bool m_protects_core = false;                    // +0xD8C, once it is on its path
    HitSpeed m_speed;                                // +0xD90
    // +0xDA0 not kept, 4 bytes: those floors, g_nav_mesh's here
    int32_t m_own_floor = -1;                        // +0xDA4, which of them is under it; -1: none, as the next
    int32_t m_her_floor = -1;                        // +0xDA8
    Touch m_ground;                                  // +0xDAC, under it while it flies
    const ActionCall::Span* m_mouth_tag = nullptr;   // +0xDE4, of the action that has the lightning there now, as the next
    const ActionCall::Span* m_shell_tag = nullptr;   // +0xDE8
    float m_shell_seen_for = 0;                      // +0xDEC, seconds until it is hidden
    float m_thrown_for = 0;                          // +0xDF0, seconds until a Super Missile can throw it again
    float m_since_cry = -1.0f;                       // +0xDF4, seconds, in its lair
    float m_cries_at = -1.0f;                        // +0xDF8, when that is so many
    Vector3 m_lair_tile{0, 0, 0};                    // +0xDFC, the block whose going lets it out
    StringId m_lair_callback{""};                    // +0xE08, the script's function that does
    float m_stagger_damage = 0;                      // +0xE0C
    float m_since_stagger = -1.0f;                   // +0xE10, seconds; below 0: never
    float m_arena_life = -1.0f;                      // +0xE14, it came with that much of its life, and recovers no more; below 0: with all
    StringId m_last_sting{""};                       // +0xE18, the action with which its last one began
    float m_no_sparks_for = 0;                       // +0xE2C, seconds, after those of a hit that was kept off
    CGammaAerialRammingAttack m_ram;                 // +0xE30
    CGammaElectricDischargeAirAttack m_discharge_air;   // +0xFA8
    CGammaElectricDischargeTargetedAttack m_aimed_discharge_air;   // +0xFC0
    CGammaStingAttack m_sting;                       // +0xFE4
    CGammaUnblockeableStingAttack m_unblockable_sting;   // +0xFFC
    CGammaElectricDischargeAttack m_discharge;       // +0x1014
    CGammaElectricDischargeTargetedAttack m_aimed_discharge;   // +0x1034
    CGammaElectrifyAttack m_electrify;               // +0x1058
    CGammaElectricPulseAttack m_pulse;               // +0x1078
    CGammaElectricPulseAttack m_pulse_air;           // +0x108C
    CGammaElectricMinesAttack m_mines_attack;        // +0x10A0
    CGammaGiantElectricMineAttack m_giant_mine_attack;   // +0x10BC
    CGammaClimbAttack m_climb_attack;                // +0x10D8
    CGammaLandingAttack m_landing;                   // +0x10F0
    CGammaTakeOffAttack m_takeoff;                   // +0x110C

 protected:
    float most_life() const override;                                // @ 0x003118F4
    bool begins_whole() const override { return m_is_in_valve; }     // in 0x002E915C

 private:
    const char* arena() const;                       // the fight that its spawn group is one cave of, or ""
    bool reaches(const CEntity* valve) const;        // Samus isn't between them. @ 0x005AD9A4
    void thaw(bool takes_off);                       // @ 0x0030FCD0
    void step_sight(float delta);                    // @ 0x00311B98
    void protect_core(float delta);                  // @ 0x00312470
    void color_by_ice(bool on);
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
