// The numbers of the enemies: their life, what they do to Samus, how long ice holds them, how they sound and attack
// together. The names are the original's own for them: Autoad, Autrack, ManicMinerBot (Diggernaut), "stronger" and
// "black" for the harder kinds.
#pragma once
#include "game/tunables/tunable.h"

namespace msr::game {

// vtable 0x006E4580
class CTunableCharClassAIComponent : public CTunable {
 public:
    static CClass s_class;                           // @ 0x007835AC
    static CTunableCharClassAIComponent s_tunable;   // @ 0x007834A4
    static constexpr char kGroup[] = "Life";
    static void declare(Declare<CTunableCharClassAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float alpha_newborn;             // +0x38
    float alpha;                     // +0x3C
    float alpha_evolved;             // +0x40
    float arachnus;                  // +0x44
    float arachnus_ball;             // +0x48
    float autoad;                    // +0x4C
    float autoad_black;              // +0x50
    float autrack;                   // +0x54
    float autrack_black;             // +0x58
    float baby_hatchling;            // +0x5C
    float blob_thrower;              // +0x60
    float chute_leech;               // +0x64
    float drivel;                    // +0x68
    float drivel_stronger;           // +0x6C
    float fleech_swarm;              // +0x70
    float gamma;                     // +0x74
    float gamma_evolved;             // +0x78
    float gawron;                    // +0x7C
    float glow_fly;                  // +0x80
    float glow_fly_puzzle;           // +0x84
    float gunzoo;                    // +0x88
    float gravitt;                   // +0x8C
    float gravitt_adamant;           // +0x90
    float gullugg;                   // +0x94
    float gullugg_stronger;          // +0x98
    float gullugg_electric;          // +0x9C
    float halzyn;                    // +0xA0
    float hornoad;                   // +0xA4
    float hornoad_stronger;          // +0xA8
    float manic_miner_bot;           // +0xAC
    float manic_miner_bot_hidden;    // +0xB0
    float metroid;                   // +0xB4
    float moheek;                    // +0xB8
    float moheek_wall;               // +0xBC
    float moto;                      // +0xC0
    float moto_stronger;             // +0xC4
    float omega;                     // +0xC8
    float omega_evolved;             // +0xCC
    float queen;                     // +0xD0
    float ramulken;                  // +0xD4
    float ramulken_stronger;         // +0xD8
    float ridley;                    // +0xDC
    float rock_icicle;               // +0xE0
    float tsumuri;                   // +0xE4
    float tsumuri_alternative;       // +0xE8
    float wall_fire_ball;            // +0xEC
    float wall_fire_ball_black;      // +0xF0
    float wall_fire_flame;           // +0xF4
    float wall_fire_flame_black;     // +0xF8
    float zeta;                      // +0xFC
    float zeta_evolved;              // +0x100
    float blocking_plant;            // +0x104
};

// The damage of each attack. "_energy" is taken from Samus's Aeion.
// vtable 0x006E4644
class CTunableCharClassAttackComponent : public CTunable {
 public:
    static CClass s_class;                               // @ 0x0078E7C0
    static CTunableCharClassAttackComponent s_tunable;   // @ 0x0078E4AC
    static constexpr char kGroup[] = "Damage";
    static void declare(Declare<CTunableCharClassAttackComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float alpha_default;                                 // +0x38
    float alpha_aerial_ramming;                          // +0x3C
    float alpha_triple_aerial_ramming;                   // +0x40
    float alpha_electric_mine;                           // +0x44
    float alpha_evolved_default;                         // +0x48
    float alpha_evolved_aerial_ramming;                  // +0x4C
    float alpha_evolved_triple_aerial_ramming;           // +0x50
    float alpha_evolved_giant_electric_mine;             // +0x54
    float alpha_newborn_default;                         // +0x58
    float alpha_newborn_aerial_ramming;                  // +0x5C
    float alpha_newborn_triple_aerial_ramming;           // +0x60
    float alpha_newborn_electric_mine;                   // +0x64
    float arachnus_default;                              // +0x68
    float arachnus_energy_wave;                          // +0x6C
    float arachnus_fire_splash;                          // +0x70
    float autoad_default;                                // +0x74
    float autoad_shockwave_energy;                       // +0x78
    float autoad_shockwave;                              // +0x7C
    float autoad_disable_time;                           // +0x80
    float autoad_black_default;                          // +0x84
    float autoad_black_shockwave;                        // +0x88
    float autoad_black_shockwave_energy;                 // +0x8C
    float autoad_black_disable_time;                     // +0x90
    float autrack_default;                               // +0x94
    float autrack_shot;                                  // +0x98
    float autrack_black_default;                         // +0x9C
    float autrack_black_shot;                            // +0xA0
    float blob_thrower_default;                          // +0xA4
    float chute_leech_default;                           // +0xA8
    float drivel_default;                                // +0xAC
    float drivel_acid_bomb;                              // +0xB0
    float drivel_stronger_default;                       // +0xB4
    float drivel_stronger_acid_bomb;                     // +0xB8
    float drivel_stronger_acid_drool;                    // +0xBC
    float fleech_swarm_default;                          // +0xC0
    float fleech_swarm_rate;                             // +0xC4
    float bee_swarm_default;                             // +0xC8
    float gamma_default;                                 // +0xCC
    float gamma_aerial_ramming;                          // +0xD0
    float gamma_sting;                                   // +0xD4
    float gamma_unblockable_sting;                       // +0xD8
    float gamma_electric_discharge;                      // +0xDC
    float gamma_electric_discharge_air;                  // +0xE0
    float gamma_electrify;                               // +0xE4
    float gamma_climb;                                   // +0xE8
    float gamma_electric_pulse;                          // +0xEC
    float gamma_electric_mine;                           // +0xF0
    float gamma_evolved_default;                         // +0xF4
    float gamma_evolved_aerial_ramming;                  // +0xF8
    float gamma_evolved_sting;                           // +0xFC
    float gamma_evolved_unblockable_sting;               // +0x100
    float gamma_evolved_electric_discharge;              // +0x104
    float gamma_evolved_electric_discharge_air;          // +0x108
    float gamma_evolved_electrify;                       // +0x10C
    float gamma_evolved_climb;                           // +0x110
    float gamma_evolved_electric_pulse;                  // +0x114
    float gamma_evolved_giant_electric_mine;             // +0x118
    float gawron_default;                                // +0x11C
    float glow_fly_default;                              // +0x120
    float glow_fly_explosion;                            // +0x124
    float glow_fly_puzzle_explosion;                     // +0x128
    float gravitt_default;                               // +0x12C
    float gravitt_buried;                                // +0x130
    float gravitt_adamant_default;                       // +0x134
    float gravitt_adamant_buried;                        // +0x138
    float gullugg_default;                               // +0x13C
    float gullugg_dive;                                  // +0x140
    float gullugg_stronger_default;                      // +0x144
    float gullugg_stronger_dive;                         // +0x148
    float gullugg_electric_default;                      // +0x14C
    float gullugg_electric_dive;                         // +0x150
    float parabite_default;                              // +0x154
    float gunzoo_default;                                // +0x158
    float gunzoo_laser_wall;                             // +0x15C
    float halzyn_default;                                // +0x160
    float halzyn_stomp_down;                             // +0x164
    float halzyn_stomp_up;                               // +0x168
    float hornoad_default;                               // +0x16C
    float hornoad_charge;                                // +0x170
    float hornoad_stronger_default;                      // +0x174
    float hornoad_stronger_charge;                       // +0x178
    float hornoad_stronger_spit;                         // +0x17C
    float manic_miner_bot_default;                       // +0x180
    float manic_miner_bot_whipping_drills;               // +0x184
    float manic_miner_bot_rotating_drills;               // +0x188
    float manic_miner_bot_crushing_drills;               // +0x18C
    float manic_miner_bot_crushing_drills_sonic_wave;    // +0x190
    float manic_miner_bot_multiple_piercing_laser;       // +0x194
    float manic_miner_bot_absorption_vortex;             // +0x198
    float manic_miner_bot_rock;                          // +0x19C
    float manic_miner_bot_grab;                          // +0x1A0
    float manic_miner_bot_stun_drills;                   // +0x1A4
    float manic_miner_bot_hidden_default;                // +0x1A8
    float manic_miner_bot_rotating_laser;                // +0x1AC
    float manic_miner_bot_final_stun;                    // +0x1B0
    float meboid_default;                                // +0x1B4
    float metroid_default;                               // +0x1B8
    float moheek_default;                                // +0x1BC
    float moheek_electrify_floor;                        // +0x1C0
    float moheek_wall_default;                           // +0x1C4
    float moheek_wall_ram;                               // +0x1C8
    float moto_default;                                  // +0x1CC
    float moto_charge;                                   // +0x1D0
    float moto_stronger_default;                         // +0x1D4
    float moto_stronger_charge;                          // +0x1D8
    float mumbo_default;                                 // +0x1DC
    float omega_default;                                 // +0x1E0
    float omega_bite;                                    // +0x1E4
    float omega_claw;                                    // +0x1E8
    float omega_plasma_arc;                              // +0x1EC
    float omega_plasma_front;                            // +0x1F0
    float omega_plasma_stream;                           // +0x1F4
    float omega_slap;                                    // +0x1F8
    float omega_tail;                                    // +0x1FC
    float omega_stalactite;                              // +0x200
    float omega_plasma_pool;                             // +0x204
    float omega_evolved_default;                         // +0x208
    float omega_evolved_bite;                            // +0x20C
    float omega_evolved_claw;                            // +0x210
    float omega_evolved_plasma_arc;                      // +0x214
    float omega_evolved_plasma_front;                    // +0x218
    float omega_evolved_plasma_stream;                   // +0x21C
    float omega_evolved_slap;                            // +0x220
    float omega_evolved_tail;                            // +0x224
    float omega_evolved_stalactite;                      // +0x228
    float omega_evolved_plasma_pool;                     // +0x22C
    float queen_default;                                 // +0x230
    float queen_plasma_arc;                              // +0x234
    float queen_plasma_balls;                            // +0x238
    float queen_inside;                                  // +0x23C
    float queen_crushing;                                // +0x240
    float queen_short_assault;                           // +0x244
    float queen_giant_bite;                              // +0x248
    float ramulken_default;                              // +0x24C
    float ramulken_rush_attack;                          // +0x250
    float ramulken_stronger_default;                     // +0x254
    float ramulken_stronger_rush_attack;                 // +0x258
    float ridley_default;                                // +0x25C
    float ridley_tail_pricks;                            // +0x260
    float ridley_tail_pricks_advanced;                   // +0x264
    float ridley_tail_pricks_advanced_shockwave;         // +0x268
    float ridley_circular_tail;                          // +0x26C
    float ridley_tail_sweep;                             // +0x270
    float ridley_fire_ball;                              // +0x274
    float ridley_fire_ball_big;                          // +0x278
    float ridley_landing;                                // +0x27C
    float ridley_grab;                                   // +0x280
    float ridley_swipe;                                  // +0x284
    float ridley_fire_sweep_ball;                        // +0x288
    float ridley_fire_sweep_shockwave;                   // +0x28C
    float ridley_mega_swipe;                             // +0x290
    float ridley_stomp;                                  // +0x294
    float ridley_drained;                                // +0x298
    float rock_icicle_default;                           // +0x29C
    float tsumuri_default;                               // +0x2A0
    float tsumuri_alternative_default;                   // +0x2A4
    float wall_fire_ball_default;                        // +0x2A8
    float wall_fire_ball;                                // +0x2AC
    float wall_fire_ball_black_default;                  // +0x2B0
    float wall_fire_ball_black;                          // +0x2B4
    float wall_fire_flame_default;                       // +0x2B8
    float wall_fire_flame;                               // +0x2BC
    float wall_fire_flame_black_default;                 // +0x2C0
    float wall_fire_flame_black;                         // +0x2C4
    float zeta_default;                                  // +0x2C8
    float zeta_bite;                                     // +0x2CC
    float zeta_close_fire;                               // +0x2D0
    float zeta_recovery;                                 // +0x2D4
    float zeta_death_ceiling;                            // +0x2D8
    float zeta_yank;                                     // +0x2DC
    float zeta_fire_ball;                                // +0x2E0
    float zeta_bouncing_fire_ball;                       // +0x2E4
    float zeta_evolved_default;                          // +0x2E8
    float zeta_evolved_bite;                             // +0x2EC
    float zeta_evolved_close_fire;                       // +0x2F0
    float zeta_evolved_recovery;                         // +0x2F4
    float zeta_evolved_death_ceiling;                    // +0x2F8
    float zeta_evolved_yank;                             // +0x2FC
    float zeta_evolved_fire_ball;                        // +0x300
    float zeta_evolved_bouncing_fire_ball;               // +0x304
    float arachnus_statue;                               // +0x308
    float tsumuri_acid_drool;                            // +0x30C
    float tsumuri_alternative_acid_drool;                // +0x310
};

// Seconds in the ice, after a charged shot of the Ice Beam and after a plain one, its colors, and how much more or less a
// frozen enemy takes.
// vtable 0x006E4374
class CTunableFrozenComponent : public CTunable {
 public:
    static CClass s_class;                      // @ 0x0078F488
    static CTunableFrozenComponent s_tunable;   // @ 0x0078F31C
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableFrozenComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float charged_color_r;                    // +0x38
    float charged_color_g;                    // +0x3C
    float charged_color_b;                    // +0x40
    float charged_color_a;                    // +0x44
    float color_r;                            // +0x48
    float color_g;                            // +0x4C
    float color_b;                            // +0x50
    float color_a;                            // +0x54
    float unfreeze_color_r;                   // +0x58
    float unfreeze_color_g;                   // +0x5C
    float unfreeze_color_b;                   // +0x60
    float default_color_r;                    // +0x64
    float default_color_g;                    // +0x68
    float default_color_b;                    // +0x6C
    float default_color_a;                    // +0x70
    float normal_ice_model_min_scale;         // +0x74
    float chute_leech_charged;                // +0x78
    float chute_leech;                        // +0x7C
    float drivel_charged;                     // +0x80
    float drivel;                             // +0x84
    float drivel_stronger_charged;            // +0x88
    float drivel_stronger;                    // +0x8C
    float gawron_charged;                     // +0x90
    float gawron;                             // +0x94
    float glow_fly_charged;                   // +0x98
    float glow_fly;                           // +0x9C
    float glow_fly_puzzle_charged;            // +0xA0
    float glow_fly_puzzle;                    // +0xA4
    float gravitt_charged;                    // +0xA8
    float gravitt;                            // +0xAC
    float gravitt_adamant_charged;            // +0xB0
    float gravitt_adamant;                    // +0xB4
    float gullugg_charged;                    // +0xB8
    float gullugg;                            // +0xBC
    float gullugg_stronger_charged;           // +0xC0
    float gullugg_stronger;                   // +0xC4
    float gullugg_electric_charged;           // +0xC8
    float gullugg_electric;                   // +0xCC
    float halzyn_charged;                     // +0xD0
    float halzyn;                             // +0xD4
    float hornoad_charged;                    // +0xD8
    float hornoad;                            // +0xDC
    float hornoad_stronger_charged;           // +0xE0
    float hornoad_stronger;                   // +0xE4
    float metroid_charged;                    // +0xE8
    float metroid;                            // +0xEC
    float moheek_charged;                     // +0xF0
    float moheek;                             // +0xF4
    float moheek_wall_charged;                // +0xF8
    float moheek_wall;                        // +0xFC
    float moto_charged;                       // +0x100
    float moto;                               // +0x104
    float moto_stronger_charged;              // +0x108
    float moto_stronger;                      // +0x10C
    float ramulken_charged;                   // +0x110
    float ramulken;                           // +0x114
    float ramulken_stronger_charged;          // +0x118
    float ramulken_stronger;                  // +0x11C
    float rock_icicle_charged;                // +0x120
    float rock_icicle;                        // +0x124
    float tsumuri_charged;                    // +0x128
    float tsumuri;                            // +0x12C
    float tsumuri_alternative_charged;        // +0x130
    float tsumuri_alternative;                // +0x134
    float power_beam_damage_factor;           // +0x138
    float wave_beam_damage_factor;            // +0x13C
    float spazer_beam_damage_factor;          // +0x140
    float plasma_beam_damage_factor;          // +0x144
    float ice_beam_damage_factor;             // +0x148
    float grapple_beam_damage_factor;         // +0x14C
    float missile_damage_factor;              // +0x150
    float super_missile_damage_factor;        // +0x154
    float wave_beam_boost_damage_factor;      // +0x158
    float spazer_beam_boost_damage_factor;    // +0x15C
    float plasma_beam_boost_damage_factor;    // +0x160
    float bomb_damage_factor;                 // +0x164
    float spider_impulse_damage_factor;       // +0x168
};

// vtable 0x006E44F4
class CTunableEnemyLifeComponent : public CTunable {
 public:
    static CClass s_class;                         // @ 0x0079B01C
    static CTunableEnemyLifeComponent s_tunable;   // @ 0x0079AFE0
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableEnemyLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float death_phase_displacement_factor_override;    // +0x38
};

// How far shots reach into a swarm.
// vtable 0x006E4698
class CTunableSwarmDamage : public CTunable {
 public:
    static CClass s_class;                  // @ 0x0078E1B0
    static CTunableSwarmDamage s_tunable;   // @ 0x0078E164
    static constexpr char kGroup[] = "Swarms damage";
    static void declare(Declare<CTunableSwarmDamage>& d);
    const CClass* get_class() const override { return &s_class; }

    float charged_impact_extra_radius;           // +0x38
    float lightning_armor_impact_radius;         // +0x3C
    float missile_collider_radius;               // +0x40
    float missile_splash_damage_radius;          // +0x44
    float super_missile_splash_damage_radius;    // +0x48
};

// vtable 0x006E45D4
class CFleechSwarmSound : public CTunable {
 public:
    static CClass s_class;                // @ 0x00783FEC
    static CFleechSwarmSound s_tunable;   // @ 0x00783F8C
    static constexpr char kGroup[] = "Sound";
    static void declare(Declare<CFleechSwarmSound>& d);
    const CClass* get_class() const override { return &s_class; }

    String relax;      // +0x38
    String pursuit;    // +0x4C
};

// vtable 0x006E47F4
class CFleechSwarmEffectsSound : public CTunable {
 public:
    static CClass s_class;                       // @ 0x00784134
    static CFleechSwarmEffectsSound s_tunable;   // @ 0x00784098
    static constexpr char kGroup[] = "Sound";
    static void declare(Declare<CFleechSwarmEffectsSound>& d);
    const CClass* get_class() const override { return &s_class; }

    String death_1;    // +0x38
    String death_2;    // +0x4C
    String relax;      // +0x60
    String tear;       // +0x74
    String pursuit;    // +0x88
};

// vtable 0x006E0C04
class CTunableTeamManager : public CTunable {
 public:
    static CClass s_class;                  // @ 0x0079C0A0
    static CTunableTeamManager s_tunable;   // @ 0x0079C060
    static constexpr char kGroup[] = "AI";
    static void declare(Declare<CTunableTeamManager>& d);
    const CClass* get_class() const override { return &s_class; }

    float coordinated_attacks_min_time;    // +0x38
    float coordinated_attacks_max_time;    // +0x3C
};

// vtable 0x006E4484
class CTunableHusks : public CTunable {
 public:
    static CClass s_class;            // @ 0x00798D28
    static CTunableHusks s_tunable;   // @ 0x00798CF0
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableHusks>&);
    const CClass* get_class() const override { return &s_class; }
};

}  // namespace msr::game
