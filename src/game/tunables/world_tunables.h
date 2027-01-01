// The numbers of the world around Samus: items, doors, triggers, the maps, sound, the credits and the game's own tools.
#pragma once
#include "game/tunables/tunable.h"

namespace msr::game {

// vtable 0x006E0BE8
class CTunableMusicVolume : public CTunable {
 public:
    static CClass s_class;                  // @ 0x007708BC
    static CTunableMusicVolume s_tunable;   // @ 0x00770880
    static constexpr char kGroup[] = "MUSIC";
    static void declare(Declare<CTunableMusicVolume>& d);
    const CClass* get_class() const override { return &s_class; }

    float in_menu;    // +0x38
};

// vtable 0x006E4358
class CTunableSubAreaManager : public CTunable {
 public:
    static CClass s_class;                     // @ 0x00770B4C
    static CTunableSubAreaManager s_tunable;   // @ 0x00770B0C
    static constexpr char kGroup[] = "SubAreaManager";
    static void declare(Declare<CTunableSubAreaManager>& d);
    const CClass* get_class() const override { return &s_class; }

    float max_lights_fade_in_time;     // +0x38
    float max_lights_fade_out_time;    // +0x3C
};

// The echo. The original tells whoever plays it of every change. Left out: only a developers' menu makes one (docs/audio.md, "Not here yet").
// vtable 0x006E8D7C
class Reverb : public CTunable {
 public:
    static CClass s_class;     // @ 0x00771E80
    static Reverb s_tunable;   // @ 0x00771DD4
    static constexpr char kGroup[] = "Sound";
    static void declare(Declare<Reverb>& d);
    const CClass* get_class() const override { return &s_class; }

    int32_t get_reflection_time() const { return reflection_time; }            // 0x005E8990
    void set_reflection_time(int32_t ms) { reflection_time = ms; }             // 0x005E8998
    int32_t get_fused_time() const { return fused_time; }                      // 0x005E8850
    void set_fused_time(int32_t ms) { fused_time = ms; }                       // 0x005E8858
    int32_t get_pre_delay_time() const { return pre_delay_time; }              // 0x005E88F0
    void set_pre_delay_time(int32_t ms) { pre_delay_time = ms; }               // 0x005E88F8
    float get_coloration() const { return coloration; }                        // 0x005E88A0
    void set_coloration(float share) { coloration = share; }                   // 0x005E88A8
    float get_damping() const { return damping; }                              // 0x005E8760
    void set_damping(float share) { damping = share; }                         // 0x005E8768
    float get_early_gain() const { return early_gain; }                        // 0x005E87B0
    void set_early_gain(float gain) { early_gain = gain; }                     // 0x005E87B8
    float get_fused_gain() const { return fused_gain; }                        // 0x005E8800
    void set_fused_gain(float gain) { fused_gain = gain; }                     // 0x005E8808
    bool get_high_pass_damping() const { return high_pass_damping; }           // 0x005E8940
    void set_high_pass_damping(bool on) { high_pass_damping = on; }            // 0x005E8948
    // Given in frames of 160 samples.
    int32_t get_comb_0_frames() const { return int32_t(comb_0_size / 160); }          // 0x005E89E0
    void set_comb_0_frames(int32_t n) { comb_0_size = uint32_t(n) * 160; }            // 0x005E89F8
    int32_t get_comb_1_frames() const { return int32_t(comb_1_size / 160); }          // 0x005E8A48
    void set_comb_1_frames(int32_t n) { comb_1_size = uint32_t(n) * 160; }            // 0x005E8A60
    int32_t get_all_pass_frames() const { return int32_t(all_pass_size / 160); }      // 0x005E8AB0
    void set_all_pass_frames(int32_t n) { all_pass_size = uint32_t(n) * 160; }        // 0x005E8AC8

    int32_t reflection_time;    // +0x38, milliseconds
    int32_t fused_time;         // +0x3C
    int32_t pre_delay_time;     // +0x40
    float coloration;           // +0x44, 0 to 1
    float damping;              // +0x48
    float early_gain;           // +0x4C
    float fused_gain;           // +0x50
    bool high_pass_damping;     // +0x54
    uint32_t comb_0_size;       // +0x58, samples
    uint32_t comb_1_size;       // +0x5C
    uint32_t all_pass_size;     // +0x60
    // +0x64 not kept, 12 bytes: whom to tell of a change, and by which function
};

// vtable 0x006E8D60
class SoundModifiers : public CTunable {
 public:
    static CClass s_class;             // @ 0x00771EA0
    static SoundModifiers s_tunable;   // @ 0x00771E44
    static constexpr char kGroup[] = "Sound";
    static void declare(Declare<SoundModifiers>& d);
    const CClass* get_class() const override { return &s_class; }

    float headphones_volume_factor;    // +0x38
};

// "ADN" is DNA: the Metroid DNA and the altars that take it.
// vtable 0x006E4548
class CTunableADNComponent : public CTunable {
 public:
    static CClass s_class;                   // @ 0x0077B4D4
    static CTunableADNComponent s_tunable;   // @ 0x0077B49C
    static constexpr char kGroup[] = "ADN";
    static void declare(Declare<CTunableADNComponent>&);
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006E45F0
class CTunableADNScannerUserComponent : public CTunable {
 public:
    static CClass s_class;                              // @ 0x0077B608
    static CTunableADNScannerUserComponent s_tunable;   // @ 0x0077B58C
    static constexpr char kGroup[] = "ADN";
    static void declare(Declare<CTunableADNScannerUserComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float follow_camera_min_z;                         // +0x38
    float follow_camera_max_z;                         // +0x3C
    float follow_camera_min_z_distance;                // +0x40
    float follow_camera_max_z_distance;                // +0x44
    float follow_camera_no_scene_offset_distance;      // +0x48
    float follow_camera_exit_interp;                   // +0x4C
    float follow_camera_exit_interp_time;              // +0x50
    float follow_camera_exit_interp_in_scene_time;     // +0x54
    float min_travel_distance_x;                       // +0x58
    float max_travel_distance_x;                       // +0x5C
    String scan_material_fx;                           // +0x60
    float first_time_fade_step_time;                   // +0x74
    float first_time_faded_idle_time;                  // +0x78
};

// vtable 0x006E44D8
class CTunableDroppable : public CTunable {
 public:
    static CClass s_class;                // @ 0x0078EBE8
    static CTunableDroppable s_tunable;   // @ 0x0078EBA8
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableDroppable>& d);
    const CClass* get_class() const override { return &s_class; }

    float spawn_speed_factor;    // +0x38
    float max_spawn_velocity;    // +0x3C
};

// What enemies drop. "Crazy" is the original's word.
// vtable 0x006E42CC
class CTunableDropComponent : public CTunable {
 public:
    static CClass s_class;                    // @ 0x0078F0C0
    static CTunableDropComponent s_tunable;   // @ 0x0078F068
    static constexpr char kGroup[] = "Drop";
    static void declare(Declare<CTunableDropComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    int32_t crazy_min_energy;                        // +0x38
    int32_t crazy_max_energy;                        // +0x3C
    int32_t crazy_min_big_energy;                    // +0x40
    int32_t crazy_max_big_energy;                    // +0x44
    int32_t drop_energy_when_no_abilities_mode;      // +0x48
    bool fade_energy_when_no_abilities;              // +0x4C
    float time_to_fade;                              // +0x50
    bool use_crazy_weapon_boost;                     // +0x54
};

// The items lying about: how they fly, blink and are picked up, and what each gives.
// vtable 0x006E460C
class CTunableDroppableBillboard : public CTunable {
 public:
    static CClass s_class;                         // @ 0x00798C64
    static CTunableDroppableBillboard s_tunable;   // @ 0x00798BD4
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableDroppableBillboard>& d);
    const CClass* get_class() const override { return &s_class; }

    float spawn_speed_factor;                // +0x38
    float max_spawn_velocity;                // +0x3C
    float max_time_alive;                    // +0x40
    float time_to_start_blinking;            // +0x44
    float blink_period;                      // +0x48
    float max_squared_distance_to_absorb;    // +0x4C
    StringId missile_current;                // +0x50, the inventory's names
    StringId missile_max;                    // +0x54
    StringId super_missile_current;          // +0x58
    StringId super_missile_max;              // +0x5C
    StringId power_bomb_current;             // +0x60
    StringId power_bomb_max;                 // +0x64
    float life_amount;                       // +0x68
    float life_big_amount;                   // +0x6C
    float energy_amount;                     // +0x70
    float energy_big_amount;                 // +0x74
    float missile_amount;                    // +0x78
    float super_missile_amount;              // +0x7C
    float power_bomb_amount;                 // +0x80
    float time_spawning;                     // +0x84
    float time_spawning_melee;               // +0x88
    float time_to_be_collectible;            // +0x8C
};

// vtable 0x006E4468
class CTunableDoorLifeComponent : public CTunable {
 public:
    static CClass s_class;                        // @ 0x00790C20
    static CTunableDoorLifeComponent s_tunable;   // @ 0x00790B54
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableDoorLifeComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float phase_displacement_factor_override;    // +0x38
};

// vtable 0x006E4C4C
class CTunableUnlockAreaSmartObjectComponent : public CTunable {
 public:
    static CClass s_class;                                     // @ 0x00792090
    static CTunableUnlockAreaSmartObjectComponent s_tunable;   // @ 0x00792040
    static constexpr char kGroup[] = "UnlockArea";
    static void declare(Declare<CTunableUnlockAreaSmartObjectComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    float ignore_input_time;    // +0x38
    String dialog_id;           // +0x3C
};

// vtable 0x006E4FD0
class CTunableMetroidRadar : public CTunable {
 public:
    static CClass s_class;                   // @ 0x00797DB4
    static CTunableMetroidRadar s_tunable;   // @ 0x00797D68
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableMetroidRadar>& d);
    const CClass* get_class() const override { return &s_class; }

    float detection_distance_in_tiles;    // +0x38
    float min_blink_speed;                // +0x3C
    float max_blink_speed;                // +0x40
    float unit_length;                    // +0x44
    float update_frequency;               // +0x48
};

// vtable 0x006E5368
class CTunableMinimapScenario : public CTunable {
 public:
    static CClass s_class;                      // @ 0x00798044
    static CTunableMinimapScenario s_tunable;   // @ 0x00798008
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableMinimapScenario>& d);
    const CClass* get_class() const override { return &s_class; }

    int32_t scanning_pulse_radius_in_tiles;    // +0x38
};

// vtable 0x006E7788
class CShapeEditorTunables : public CTunable {
 public:
    static CClass s_class;                   // @ 0x00798878
    static CShapeEditorTunables s_tunable;   // @ 0x00798838
    static constexpr char kGroup[] = "Editor";
    static void declare(Declare<CShapeEditorTunables>& d);
    const CClass* get_class() const override { return &s_class; }

    float vertex_selection_radius;    // +0x38
    float edge_selection_radius;      // +0x3C
};

// vtable 0x006E8D98
class CTunableCutscene : public CTunable {
 public:
    static CClass s_class;               // @ 0x00799788
    static CTunableCutscene s_tunable;   // @ 0x00799748
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableCutscene>& d);
    const CClass* get_class() const override { return &s_class; }

    float listener_to_target_distance;    // +0x38
};

// How things sound under water and in lava.
// vtable 0x006E4400
class CTunableTriggerComponent : public CTunable {
 public:
    static CClass s_class;                       // @ 0x0079A5E8
    static CTunableTriggerComponent s_tunable;   // @ 0x0079A5A0
    static constexpr char kGroup[] = "";
    static void declare(Declare<CTunableTriggerComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    int32_t water_reverb;             // +0x38
    int32_t water_low_pass_filter;    // +0x3C
    int32_t lava_reverb;              // +0x40
    int32_t lava_low_pass_filter;     // +0x44
};

// The original recolors running credits at once when a color changes. Left out: nothing but the developers' settings changes one then.
// vtable 0x006E0BCC
class CTunableCredits : public CTunable {
 public:
    static CClass s_class;              // @ 0x0079BBAC
    static CTunableCredits s_tunable;   // @ 0x0079BB18
    static constexpr char kGroup[] = "CREDITS";
    static void declare(Declare<CTunableCredits>& d);
    const CClass* get_class() const override { return &s_class; }

    Vector3 get_title_color() const { return title_color; }                        // 0x005E3F28
    void set_title_color(const Vector3& color) { title_color = color; }            // 0x005E3F34
    Vector3 get_subtitle_color() const { return subtitle_color; }                  // 0x005E3FB8
    void set_subtitle_color(const Vector3& color) { subtitle_color = color; }      // 0x005E3FC4
    Vector3 get_entry_color() const { return entry_color; }                        // 0x005E3E98
    void set_entry_color(const Vector3& color) { entry_color = color; }            // 0x005E3EA4

    float diorama_fade_out_time;          // +0x38
    float diorama_fade_in_time;           // +0x3C
    float camera_offset_x;                // +0x40
    // +0x44 not kept, 4 bytes: nothing registered, and its use wasn't checked
    float time_between_letters;           // +0x48
    float fade_time;                      // +0x4C
    // +0x50 not kept, 4 bytes: nothing registered, and its use wasn't checked
    float time_to_fade;                   // +0x54
    float wait_time_to_fall;              // +0x58
    float zero_suit_time;                 // +0x5C, seconds of play for the ending in the Zero Suit
    float no_shield_suit_time;            // +0x60, and for the one without the helmet's shield
    float time_to_press_start_to_skip;    // +0x64
    float diorama_stereo_factor;          // +0x68
    float first_diorama_delay;            // +0x6C
    Vector3 title_color{0, 0, 0};         // +0x70
    Vector3 subtitle_color{0, 0, 0};      // +0x7C
    Vector3 entry_color{0, 0, 0};         // +0x88
};

// vtable 0x006E4278
class CTunableArenaManager : public CTunable {
 public:
    static CClass s_class;                   // @ 0x007C4D14
    static CTunableArenaManager s_tunable;   // @ 0x007C4CD8
    static constexpr char kGroup[] = "ArenaManager";
    static void declare(Declare<CTunableArenaManager>& d);
    const CClass* get_class() const override { return &s_class; }

    float select_previous_arena_probability;    // +0x38
};

}  // namespace msr::game
