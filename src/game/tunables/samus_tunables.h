// The numbers of Samus: how she moves, what she takes, and her Aeion abilities ("special energy" is Aeion).
// The Lightning Armor's and the Beam Burst's long lists of enemies are in ability_tunables.h.
#pragma once
#include "game/tunables/tunable.h"

namespace msr::game {

// vtable 0x006E43E4
class CTunableAbilityComponent : public CTunable {
 public:
    static CClass s_class;                       // @ 0x0077A6DC
    static CTunableAbilityComponent s_tunable;   // @ 0x0077A678
    static constexpr char kGroup[] = "Player";
    static void declare(Declare<CTunableAbilityComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    // +0x38 not kept, 4 bytes: nothing registered, and its use wasn't checked
    float synchronized_block_time;                 // +0x3C
    float energy_used_on_block;                    // +0x40
    float shield_min_angle;                        // +0x44, in radians
    float shield_max_angle;                        // +0x48
    float min_time_between_melee;                  // +0x4C
    float hold_to_start_deactivating_all;          // +0x50, seconds
    float hold_to_complete_deactivating_all;       // +0x54
    // +0x58 not kept, 12 bytes: three words the constructor clears; their use wasn't checked
};

// Phase Drift: how much each boss slows down, and what that costs.
// vtable 0x006E4628
class CTunableAbilityPhaseDisplacement : public CTunable {
 public:
    static CClass s_class;                               // @ 0x0077B0F4
    static CTunableAbilityPhaseDisplacement s_tunable;   // @ 0x0077B080
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableAbilityPhaseDisplacement>& d);
    const CClass* get_class() const override { return &s_class; }

    float energy_per_second;                    // +0x38
    float alpha_factor;                         // +0x3C
    float alpha_energy_per_second;              // +0x40
    float gamma_factor;                         // +0x44
    float gamma_energy_per_second;              // +0x48
    float zeta_factor;                          // +0x4C
    float zeta_energy_per_second;               // +0x50
    float omega_factor;                         // +0x54
    float omega_energy_per_second;              // +0x58
    float queen_factor;                         // +0x5C
    float queen_energy_per_second;              // +0x60
    float ridley_factor;                        // +0x64
    float ridley_energy_per_second;             // +0x68
    float manic_miner_bot_factor;               // +0x6C
    float manic_miner_bot_energy_per_second;    // +0x70
};

// Scan Pulse.
// vtable 0x006E4564
class CTunableAbilityScanningPulse : public CTunable {
 public:
    static CClass s_class;                           // @ 0x0077B238
    static CTunableAbilityScanningPulse s_tunable;   // @ 0x0077B1B8
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableAbilityScanningPulse>& d);
    const CClass* get_class() const override { return &s_class; }

    float energy_on_activation;                          // +0x38
    float discovered_tiles_time;                         // +0x3C
    float discovered_tiles_distance;                     // +0x40
    Vector3 discovered_tile_initial_color{0, 0, 0};      // +0x44
    float discovered_tile_initial_alpha;                 // +0x50
    Vector3 discovered_tile_color{0, 0, 0};              // +0x54
    float discovered_tile_alpha;                         // +0x60
    Vector3 discovered_tile_end_color{0, 0, 0};          // +0x64
    float discovered_tile_end_alpha;                     // +0x70
    float charging_time;                                 // +0x74
    StringId charge_play_sound;                          // +0x78
    StringId charge_cancel_sound;                        // +0x7C
};

// vtable 0x006E44A0
class CTunableMorphBallMovement : public CTunable {
 public:
    static CClass s_class;                        // @ 0x007914C8
    static CTunableMorphBallMovement s_tunable;   // @ 0x00791478
    static constexpr char kGroup[] = "MorphBall";
    static void declare(Declare<CTunableMorphBallMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    float water_bomb_first_impact_factor;                   // +0x38
    float water_bomb_second_impact_factor;                  // +0x3C
    float water_bomb_third_impact_factor;                   // +0x40
    float water_bomb_fourth_impact_factor;                  // +0x44
    float water_bomb_fifth_impact_factor;                   // +0x48
    float squared_distance_to_spider_jump_with_bomb;        // +0x4C
};

// vtable 0x006E444C
class CTunableCharacterMovement : public CTunable {
 public:
    static CClass s_class;                        // @ 0x00791648
    static CTunableCharacterMovement s_tunable;   // @ 0x0079160C
    static constexpr char kGroup[] = "Player";
    static void declare(Declare<CTunableCharacterMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    float fix_position_default_tolerance;    // +0x38
};

// vtable 0x006E433C
class CTunablePlayerMovement : public CTunable {
 public:
    static CClass s_class;                     // @ 0x00799EDC
    static CTunablePlayerMovement s_tunable;   // @ 0x00799E98
    static constexpr char kGroup[] = "Player";
    static void declare(Declare<CTunablePlayerMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    float slow_down_factor;               // +0x38
    float slow_down_factor_morph_ball;    // +0x3C
    float slow_down_impulse_factor;       // +0x40
};

// vtable 0x006E4778
class CTunableSamusGrappleMovementState : public CTunable {
 public:
    static CClass s_class;                                // @ 0x007C3F08
    static CTunableSamusGrappleMovementState s_tunable;   // @ 0x007C3E48
    static constexpr char kGroup[] = "Grapple";
    static void declare(Declare<CTunableSamusGrappleMovementState>& d);
    const CClass* get_class() const override { return &s_class; }

    float init_hang_distance;                                   // +0x38
    float swing_short_distance;                                 // +0x3C
    float swing_long_distance;                                  // +0x40
    float going_to_grapple_min_speed;                           // +0x44
    float going_to_grapple_max_speed;                           // +0x48
    float going_to_swing_accel;                                 // +0x4C
    float going_to_swing_perpendicular_friction;                // +0x50
    float going_to_hang_accel;                                  // +0x54
    float going_to_hang_perpendicular_friction;                 // +0x58
    float hang_arrive_desired_time;                             // +0x5C
    float swing_arrive_desired_time;                            // +0x60
    float swing_progressive_impulse_accel;                      // +0x64
    float swing_progressive_max_time;                           // +0x68
    float swing_max_angle_cos;                                  // +0x6C
    float swing_short_perpendicular_friction;                   // +0x70
    float swing_long_perpendicular_friction;                    // +0x74
    float swing_long_perpendicular_friction_impulse;            // +0x78
    float swing_long_perpendicular_friction_impulse_braking;    // +0x7C
    float swing_direction_max_speed;                            // +0x80
    float swing_direction_accel;                                // +0x84
    float swing_yaw_speed;                                      // +0x88
    float swing_input_desired_distance_time;                    // +0x8C
    bool swing_play_animations;                                 // +0x90
    float swing_impulse_preparation_time;                       // +0x94
    float swing_keep_energy_max_accel;                          // +0x98
    float swing_min_speed_to_keep_direction;                    // +0x9C
    float swing_exit_impulse_min_speed_x;                       // +0xA0
    float swing_exit_impulse_max_speed_x;                       // +0xA4
    float swing_exit_impulse_min_velocity_y;                    // +0xA8
    float to_grapple_perpendicular_friction_interp_speed;       // +0xAC
    float to_grapple_target_distance_interp_speed;              // +0xB0
    float direction_max_speed_interp_speed;                     // +0xB4
    float gravity_multiplier;                                   // +0xB8
    float max_height_ratio_to_start_break_impulse;              // +0xBC
};

// vtable 0x006E452C
class CTunablePlayerLifeComponent : public CTunable {
 public:
    static CClass s_class;                          // @ 0x0079B1CC
    static CTunablePlayerLifeComponent s_tunable;   // @ 0x0079B174
    static constexpr char kGroup[] = "Player";
    static void declare(Declare<CTunablePlayerLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float varia_suit_damage_factor;        // +0x38
    float gravity_suit_damage_factor;      // +0x3C
    float fusion_damage_factor;            // +0x40
    float hard_mode_damage_factor;         // +0x44
    float morph_impulse_default_damage;    // +0x48
    float on_death_musics_fade;            // +0x4C
    float slomo_interp_time_dead;          // +0x50
    float slomo_interp_time_revive;        // +0x54
};

// What the amiibo's reserve tanks hold.
// vtable 0x006E4390
class CTunableReserveTanks : public CTunable {
 public:
    static CClass s_class;                   // @ 0x00799078
    static CTunableReserveTanks s_tunable;   // @ 0x00799030
    static constexpr char kGroup[] = "Amiibo";
    static void declare(Declare<CTunableReserveTanks>& d);
    const CClass* get_class() const override { return &s_class; }

    float life;             // +0x38
    float energy;           // +0x3C
    float missiles;         // +0x40
    float super_missiles;   // +0x44
};

}  // namespace msr::game
