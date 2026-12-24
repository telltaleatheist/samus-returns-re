// How much of a weapon's damage the Metroids and the other bosses take, by the part it hits.
#pragma once
#include "game/tunables/tunable.h"

namespace msr::game {

// What the six grown forms below have in common, at the same places and with the same defaults. The original repeats it in
// each. "Boost" is the weapon boost (Beam Burst), "phase" the same while Phase Drift slows time.
class MetroidFactors : public CTunable {
 public:
    float core_wave_beam_boost;             // +0x38
    float core_spazer_beam_boost;           // +0x3C
    float core_plasma_beam_boost;           // +0x40
    float core_wave_beam_boost_phase;       // +0x44
    float core_spazer_beam_boost_phase;     // +0x48
    float core_plasma_beam_boost_phase;     // +0x4C
    float core_ice_beam;                    // +0x50
    float core_charged_ice_beam;            // +0x54
    float core_missile;                     // +0x58
    float core_super_missile;               // +0x5C
    float mouth_wave_beam_boost;            // +0x60
    float mouth_spazer_beam_boost;          // +0x64
    float mouth_plasma_beam_boost;          // +0x68
    float mouth_wave_beam_boost_phase;      // +0x6C
    float mouth_spazer_beam_boost_phase;    // +0x70
    float mouth_plasma_beam_boost_phase;    // +0x74
    float mouth_ice_beam;                   // +0x78
    float mouth_charged_ice_beam;           // +0x7C
    float mouth_missile;                    // +0x80
    float mouth_super_missile;              // +0x84
    float grab_wave_beam_boost;             // +0x88
    float grab_spazer_beam_boost;           // +0x8C
    float grab_plasma_beam_boost;           // +0x90
    float grab_wave_beam_boost_phase;       // +0x94
    float grab_spazer_beam_boost_phase;     // +0x98
    float grab_plasma_beam_boost_phase;     // +0x9C
    float grab_ice_beam;                    // +0xA0
    float grab_charged_ice_beam;            // +0xA4
    float grab_missile;                     // +0xA8
    float grab_super_missile;               // +0xAC

 protected:
    template <class C> static void declare_factors(Declare<C>& d);
};

// The two Omegas' shell besides.
class OmegaFactors : public MetroidFactors {
 public:
    float shell_wave_beam_boost;            // +0xB0
    float shell_spazer_beam_boost;          // +0xB4
    float shell_plasma_beam_boost;          // +0xB8
    float shell_wave_beam_boost_phase;      // +0xBC
    float shell_spazer_beam_boost_phase;    // +0xC0
    float shell_plasma_beam_boost_phase;    // +0xC4
    float shell_wave_beam_charge;           // +0xC8
    float shell_spazer_beam_charge;         // +0xCC
    float shell_plasma_beam_charge;         // +0xD0
    float shell_wave_beam;                  // +0xD4
    float shell_spazer_beam;                // +0xD8
    float shell_plasma_beam;                // +0xDC
    float shell_ice_beam_charge;            // +0xE0
    float shell_ice_beam;                   // +0xE4
    float shell_missile;                    // +0xE8
    float shell_super_missile;              // +0xEC

 protected:
    template <class C> static void declare_omega_factors(Declare<C>& d);
};

// vtable 0x006E46B4
class CTunableCharClassAlphaAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                                // @ 0x00781C6C
    static CTunableCharClassAlphaAIComponent s_tunable;   // @ 0x00781B0C
    static constexpr char kGroup[] = "Alpha";
    static void declare(Declare<CTunableCharClassAlphaAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E46D0
class CTunableCharClassAlphaEvolvedAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                                       // @ 0x00781C8C
    static CTunableCharClassAlphaEvolvedAIComponent s_tunable;   // @ 0x00781BBC
    static constexpr char kGroup[] = "AlphaEvolved";
    static void declare(Declare<CTunableCharClassAlphaEvolvedAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E46EC
class CTunableCharClassGammaAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                                // @ 0x007856F0
    static CTunableCharClassGammaAIComponent s_tunable;   // @ 0x00785590
    static constexpr char kGroup[] = "Gamma";
    static void declare(Declare<CTunableCharClassGammaAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E4708
class CTunableCharClassGammaEvolvedAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                                       // @ 0x00785710
    static CTunableCharClassGammaEvolvedAIComponent s_tunable;   // @ 0x00785640
    static constexpr char kGroup[] = "GammaEvolved";
    static void declare(Declare<CTunableCharClassGammaEvolvedAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E4660
class CTunableCharClassZetaAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                               // @ 0x0078D1B8
    static CTunableCharClassZetaAIComponent s_tunable;   // @ 0x0078D058
    static constexpr char kGroup[] = "Zeta";
    static void declare(Declare<CTunableCharClassZetaAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E467C
class CTunableCharClassZetaEvolvedAIComponent : public MetroidFactors {
 public:
    static CClass s_class;                                      // @ 0x0078D1D8
    static CTunableCharClassZetaEvolvedAIComponent s_tunable;   // @ 0x0078D108
    static constexpr char kGroup[] = "ZetaEvolved";
    static void declare(Declare<CTunableCharClassZetaEvolvedAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E4724
class CTunableCharClassOmegaAIComponent : public OmegaFactors {
 public:
    static CClass s_class;                                // @ 0x00789020
    static CTunableCharClassOmegaAIComponent s_tunable;   // @ 0x00788E40
    static constexpr char kGroup[] = "Omega";
    static void declare(Declare<CTunableCharClassOmegaAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E4740
class CTunableCharClassOmegaEvolvedAIComponent : public OmegaFactors {
 public:
    static CClass s_class;                                       // @ 0x00789040
    static CTunableCharClassOmegaEvolvedAIComponent s_tunable;   // @ 0x00788F30
    static constexpr char kGroup[] = "OmegaEvolved";
    static void declare(Declare<CTunableCharClassOmegaEvolvedAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// The larva.
// vtable 0x006E47D8
class CTunableCharClassMetroidAIComponent : public CTunable {
 public:
    static CClass s_class;                                  // @ 0x00787E44
    static CTunableCharClassMetroidAIComponent s_tunable;   // @ 0x00787DFC
    static constexpr char kGroup[] = "Metroid";
    static void declare(Declare<CTunableCharClassMetroidAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float weapon_boost;          // +0x38
    float plasma_beam_charge;    // +0x3C
    float missile;               // +0x40
    float super_missile;         // +0x44
};

// vtable 0x006E475C
class CTunableCharClassQueenAIComponent : public CTunable {
 public:
    static CClass s_class;                                // @ 0x00789DA8
    static CTunableCharClassQueenAIComponent s_tunable;   // @ 0x00789D08
    static constexpr char kGroup[] = "Queen";
    static void declare(Declare<CTunableCharClassQueenAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float ice_beam;                       // +0x38
    float charged_ice_beam;               // +0x3C
    float missile;                        // +0x40
    float super_missile;                  // +0x44
    float boost;                          // +0x48
    float boost_phase;                    // +0x4C
    float bomb;                           // +0x50
    float power_bomb;                     // +0x54
    float stagger_ice_beam;               // +0x58
    float stagger_charged_ice_beam;       // +0x5C
    float stagger_missile;                // +0x60
    float stagger_super_missile;          // +0x64
    float stagger_boost;                  // +0x68
    float stagger_boost_phase;            // +0x6C
    float stunned_ice_beam;               // +0x70
    float stunned_charged_ice_beam;       // +0x74
    float stunned_missile;                // +0x78
    float stunned_super_missile;          // +0x7C
    float stunned_boost;                  // +0x80
    float stunned_boost_phase;            // +0x84
    float final_stagger_life;             // +0x88
    int32_t final_stagger_max_bites;      // +0x8C
    float stage_2_life_share;             // +0x90
    float stage_3_life_share;             // +0x94
    float inside_max_damage;              // +0x98
    bool life_feedback_by_stages;         // +0x9C
};

// vtable 0x006E47A8
class CTunableCharClassRidleyAIComponent : public CTunable {
 public:
    static CClass s_class;                                 // @ 0x0078B294
    static CTunableCharClassRidleyAIComponent s_tunable;   // @ 0x0078B204
    static constexpr char kGroup[] = "Ridley";
    static void declare(Declare<CTunableCharClassRidleyAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float plasma_beam;                     // +0x38
    float plasma_beam_charge;              // +0x3C
    float plasma_beam_boost;               // +0x40
    float plasma_beam_boost_phase;         // +0x44
    float ice_beam;                        // +0x48
    float charged_ice_beam;                // +0x4C
    float missile;                         // +0x50
    float super_missile;                   // +0x54
    float bomb;                            // +0x58
    float power_bomb;                      // +0x5C
    float spider_impulse;                  // +0x60
    float grab_plasma_beam;                // +0x64
    float grab_plasma_beam_charge;         // +0x68
    float grab_plasma_beam_boost;          // +0x6C
    float grab_plasma_beam_boost_phase;    // +0x70
    float grab_ice_beam;                   // +0x74
    float grab_charged_ice_beam;           // +0x78
    float grab_missile;                    // +0x7C
    float grab_super_missile;              // +0x80
    float grab_bomb;                       // +0x84
    float grab_power_bomb;                 // +0x88
    float grab_spider_impulse;             // +0x8C
};

// Diggernaut, the "manic miner bot".
// vtable 0x006E4C68
class CTunableCharClassManicMinerBotAIComponent : public CTunable {
 public:
    static CClass s_class;                                        // @ 0x00787BE8
    static CTunableCharClassManicMinerBotAIComponent s_tunable;   // @ 0x00787B94
    static constexpr char kGroup[] = "ManicMinerBot";
    static void declare(Declare<CTunableCharClassManicMinerBotAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float head_plasma_beam;                // +0x38
    float head_plasma_beam_charge;         // +0x3C
    float head_plasma_beam_boost;          // +0x40
    float head_plasma_beam_boost_phase;    // +0x44
    float head_missile;                    // +0x48
    float head_super_missile;              // +0x4C
    float head_bomb;                       // +0x50
};

// The chase: how its camera and its speed follow Samus.
// vtable 0x006E4810
class CTunableManicMinerBotHiddenMovement : public CTunable {
 public:
    static CClass s_class;                                  // @ 0x00787158
    static CTunableManicMinerBotHiddenMovement s_tunable;   // @ 0x00787108
    static constexpr char kGroup[] = "ManicMiner";
    static void declare(Declare<CTunableManicMinerBotHiddenMovement>& d);
    const CClass* get_class() const override { return &s_class; }

    float camera_extra_z_distance;                  // +0x38
    float camera_safe_zone;                         // +0x3C
    float rubber_band_min_distance;                 // +0x40
    float rubber_band_max_distance;                 // +0x44
    float rubber_band_min_distance_speed_factor;    // +0x48
    float rubber_band_max_distance_speed_factor;    // +0x4C
};

// In the original's group "ManicMiner", though the class is the Zeta's.
// vtable 0x006E43C8
class CTunableZetaAIComponent : public CTunable {
 public:
    static CClass s_class;                      // @ 0x0078D388
    static CTunableZetaAIComponent s_tunable;   // @ 0x0078D348
    static constexpr char kGroup[] = "ManicMiner";
    static void declare(Declare<CTunableZetaAIComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float fire_arc_ball_speed;         // +0x38
    float bouncing_fire_ball_speed;    // +0x3C
};

}  // namespace msr::game
