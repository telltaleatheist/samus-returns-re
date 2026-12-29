// The numbers of Samus's weapons: damage, and the heat each adds to an enemy's shield (enemy_shield.h).
#pragma once
#include "game/combat/damage_source.h"
#include "game/tunables/tunable.h"

namespace msr::game {

// vtable 0x006E4294
class CTunablePowerBeam : public CTunable {
 public:
    static CClass s_class;                // @ 0x00790084
    static CTunablePowerBeam s_tunable;   // @ 0x0079001C
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunablePowerBeam>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E54DC
    void add_source(const char* names) { source.add(names); }           // 0x005E54F0

    float damage;                         // +0x38
    float charge_damage_factor;           // +0x3C
    // +0x40 not kept, 8 bytes: what a shot in the Beam Burst costs in Aeion; nothing registers it, and this beam never fires so
    float boost_metroid_damage_factor;    // +0x48
    DamageSources source;                 // +0x4C
    float heat;                           // +0x64
};

// vtable 0x006E0B64
class CTunableIceBeam : public CTunable {
 public:
    static CClass s_class;              // @ 0x0078FCAC
    static CTunableIceBeam s_tunable;   // @ 0x0078FC4C
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableIceBeam>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E3D48
    void add_source(const char* names) { source.add(names); }           // 0x005E3D5C

    float damage;                   // +0x38
    float charge_damage_factor;     // +0x3C
    DamageSources source;           // +0x40
    float metroid_damage_factor;    // +0x58
    float heat;                     // +0x5C
};

// vtable 0x006E0C20
class CTunableWaveBeam : public CTunable {
 public:
    static CClass s_class;               // @ 0x007906EC
    static CTunableWaveBeam s_tunable;   // @ 0x0079066C
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableWaveBeam>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E4048
    void add_source(const char* names) { source.add(names); }           // 0x005E405C

    float damage;                         // +0x38
    float charge_damage_factor;           // +0x3C
    float boost_energy;                   // +0x40
    float boost_energy_with_phase;        // +0x44
    float boost_metroid_damage_factor;    // +0x48
    DamageSources source;                 // +0x4C
    float max_heat;                       // +0x64
    float boost_max_heat;                 // +0x68
    float boost_burst_max_heat;           // +0x6C
    StringId boost_burst_camera_fx;       // +0x70
    float heat_per_shot;                  // +0x74, a share of the most
    float heat_per_boost_shot;            // +0x78
    float heat_per_boost_burst_shot;      // +0x7C
};

// vtable 0x006E4304
class CTunableSpazerBeam : public CTunable {
 public:
    static CClass s_class;                 // @ 0x007904BC
    static CTunableSpazerBeam s_tunable;   // @ 0x00790438
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableSpazerBeam>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E56A4
    void add_source(const char* names) { source.add(names); }           // 0x005E56B8

    float perpendicular_offset;           // +0x38
    float damage;                         // +0x3C
    float charge_damage_factor;           // +0x40
    float boost_energy;                   // +0x44
    float boost_energy_with_phase;        // +0x48
    float boost_metroid_damage_factor;    // +0x4C
    DamageSources source;                 // +0x50
    float max_heat;                       // +0x68
    float boost_max_heat;                 // +0x6C
    float boost_burst_max_heat;           // +0x70
    StringId boost_burst_camera_fx;       // +0x74
    float heat_per_shot;                  // +0x78, a share of the most
    float heat_per_boost_shot;            // +0x7C
    float heat_per_boost_burst_shot;      // +0x80
};

// vtable 0x006E42E8
class CTunablePlasmaBeam : public CTunable {
 public:
    static CClass s_class;                 // @ 0x0078FF70
    static CTunablePlasmaBeam s_tunable;   // @ 0x0078FEE8
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunablePlasmaBeam>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E5650
    void add_source(const char* names) { source.add(names); }           // 0x005E5664

    float perpendicular_offset;           // +0x38
    float extra_projectile_length;        // +0x3C
    float damage;                         // +0x40
    float charge_damage_factor;           // +0x44
    float boost_energy;                   // +0x48
    float boost_energy_with_phase;        // +0x4C
    float boost_metroid_damage_factor;    // +0x50
    DamageSources source;                 // +0x54
    float max_heat;                       // +0x6C
    float boost_max_heat;                 // +0x70
    float boost_burst_max_heat;           // +0x74
    StringId boost_burst_camera_fx;       // +0x78
    float heat_per_shot;                  // +0x7C, a share of the most
    float heat_per_boost_shot;            // +0x80
    float heat_per_boost_burst_shot;      // +0x84
};

// vtable 0x006E0B80
class CTunableMissile : public CTunable {
 public:
    static CClass s_class;              // @ 0x0078FE3C
    static CTunableMissile s_tunable;   // @ 0x0078FDE4
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableMissile>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E3D8C
    void add_source(const char* names) { source.add(names); }           // 0x005E3DA0

    float damage;            // +0x38
    DamageSources source;    // +0x3C
    float heat;              // +0x54
};

// vtable 0x006E43AC
class CTunableSuperMissile : public CTunable {
 public:
    static CClass s_class;                   // @ 0x007905C0
    static CTunableSuperMissile s_tunable;   // @ 0x00790568
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableSuperMissile>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E5788
    void add_source(const char* names) { source.add(names); }           // 0x005E579C

    float damage;            // +0x38
    DamageSources source;    // +0x3C
    float heat;              // +0x54
};

// vtable 0x006E8D44
class CTunableBomb : public CTunable {
 public:
    static CClass s_class;           // @ 0x0078F8A0
    static CTunableBomb s_tunable;   // @ 0x0078F848
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableBomb>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E871C
    void add_source(const char* names) { source.add(names); }           // 0x005E8730

    float damage;            // +0x38
    DamageSources source;    // +0x3C
    float heat;              // +0x54
};

// vtable 0x006E42B0
class CTunablePowerBomb : public CTunable {
 public:
    static CClass s_class;                // @ 0x00790188
    static CTunablePowerBomb s_tunable;   // @ 0x00790130
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunablePowerBomb>& d);
    const CClass* get_class() const override { return &s_class; }
    const char* source_names() const { return source.names.c_str(); }   // 0x005E5520
    void add_source(const char* names) { source.add(names); }           // 0x005E5534

    float damage;            // +0x38
    DamageSources source;    // +0x3C
    float heat;              // +0x54
};

// vtable 0x006E4320
class CTunableGrappleBeamGun : public CTunable {
 public:
    static CClass s_class;                     // @ 0x0078FA18
    static CTunableGrappleBeamGun s_tunable;   // @ 0x0078F9D8
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableGrappleBeamGun>& d);
    const CClass* get_class() const override { return &s_class; }

    float damage;    // +0x38
    float heat;      // +0x3C
};

// vtable 0x006E45B8
class CTunableGrappleBeamComponent : public CTunable {
 public:
    static CClass s_class;                           // @ 0x0078F684
    static CTunableGrappleBeamComponent s_tunable;   // @ 0x0078F640
    static constexpr char kGroup[] = "Grapple";
    static void declare(Declare<CTunableGrappleBeamComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float advance_speed;    // +0x38
    float retract_speed;    // +0x3C
    float max_length;       // +0x40
};

// Whether something stands behind Samus's back when she fires, and the sound of a hit after a miss.
// vtable 0x006E64A0
class CTunableGun : public CTunable {
 public:
    static CClass s_class;          // @ 0x0078FB14
    static CTunableGun s_tunable;   // @ 0x0078FAC4
    static constexpr char kGroup[] = "Gun";
    static void declare(Declare<CTunableGun>& d);
    const CClass* get_class() const override { return &s_class; }

    float check_back_default_distance;        // +0x38
    float check_back_analog_distance;         // +0x3C
    float check_back_analog_fall_distance;    // +0x40
    float check_back_hang_distance;           // +0x44
    float hit_missed_modifier_duration;       // +0x48
    float hit_missed_modifier_volume;         // +0x4C
};

// vtable 0x006E44BC
class CTunableSamusGunComponent : public CTunable {
 public:
    static CClass s_class;                        // @ 0x00790300
    static CTunableSamusGunComponent s_tunable;   // @ 0x007902C0
    static constexpr char kGroup[] = "Player";
    static void declare(Declare<CTunableSamusGunComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float screw_attack_damage;              // +0x38
    int32_t boost_burst_rate_of_fire;       // +0x3C
};

// The laser sight. The numbers at the names' ends are the original's, for the constants of its shader.
// vtable 0x006E425C
class CTunableAim : public CTunable {
 public:
    static CClass s_class;          // @ 0x0077B75C
    static CTunableAim s_tunable;   // @ 0x0077B6B4
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableAim>& d);
    const CClass* get_class() const override { return &s_class; }

    Vector3 locked_color_0{0, 0, 0};              // +0x38
    float locked_alpha_0;                         // +0x44
    Vector3 unlocked_color_0{0, 0, 0};            // +0x48
    float unlocked_alpha_0;                       // +0x54
    Vector3 locked_color_2{0, 0, 0};              // +0x58
    Vector3 unlocked_color_2{0, 0, 0};            // +0x64
    float locked_scale;                           // +0x70
    float unlocked_scale;                         // +0x74
    Vector3 grapple_locked_color_0{0, 0, 0};      // +0x78
    Vector3 grapple_unlocked_color_0{0, 0, 0};    // +0x84
    Vector3 grapple_locked_color_2{0, 0, 0};      // +0x90
    Vector3 grapple_unlocked_color_2{0, 0, 0};    // +0x9C
};

}  // namespace msr::game
