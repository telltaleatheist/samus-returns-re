// The AI of the Metroid Queen: her settings, and which attack comes next. docs/queen.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/reflection/class.h"
#include "game/world/boss_ai.h"
#include "game/world/queen_attacks.h"
#include "game/world/queen_combos.h"

namespace msr::game {

// vtable 0x006DB314
class CCharClassQueenAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x10F4;
    static CClass s_class;   // @ 0x00789CE8
    static void declare(Declare<CCharClassQueenAIComponent>& d);     // @ 0x003EFCF0
    const CClass* get_class() const override { return &s_class; }

    void after_reading() override;                                   // @ 0x003EFAD4
    void name_death_cameras() override;                              // @ 0x003F0618
    void add_presets() override { m_presets += 3; }                  // her stages. @ 0x003EF81C
    float preset_from(int32_t preset) const override;                // in 0x003EF81C
    void add_attacks() override;                                     // @ 0x003EEFD4
    // From her place at the top of her out to so far ahead of her as her camera goes. @ 0x005C2700
    Bounds3 fight_box(const CEntity& own) const override;
    // All but the Ice Beam, missiles, the Beam Burst and what the Spider Ball sets off, on her head and her mouth. @ 0x005C2644
    bool ignores(const CEntity& own, const Hit& hit) const override;
    // The original has reaction_to_armor too, and means to except her plasma arcs there. But it compares their name's number with that of the collider's row, so it never does. @ 0x005C286C

    int32_t time_to_fail() const;                                    // @ 0x005E7658
    void set_time_to_fail(int32_t seconds) { m_time_to_fail = float(seconds); }   // @ 0x005E766C

    CCharClassQueenCrushingAttack m_crushing;        // +0x194
    CCharClassQueenPlasmaArcAttack m_floor;          // +0x21C, the arcs are named for where they go
    CCharClassQueenPlasmaArcAttack m_floor_to_wall;  // +0x2C4
    CCharClassQueenPlasmaArcAttack m_ceiling;        // +0x36C
    CCharClassQueenPlasmaArcAttack m_ceiling_to_wall;   // +0x414
    CCharClassQueenPlasmaArcAttack m_wall_up;        // +0x4BC
    CCharClassQueenPlasmaArcAttack m_wall_down;      // +0x564
    CCharClassQueenPlasmaBallsAttack m_balls;        // +0x60C
    CCharClassQueenShakingJumpAttack m_shaking_jump;   // +0x694
    CCharClassQueenShakingJumpAttack m_shaking_jump_ceiling;   // +0x724
    CCharClassQueenRoarAttack m_roar;                // +0x7B4
    CCharClassQueenShortAssaultAttack m_short_assault;   // +0x840
    CCharClassQueenWalkFrontAttack m_walk_front;     // +0x8C8
    CCharClassQueenWalkBackAttack m_walk_back;       // +0x950
    CCharClassQueenNothingAttack m_nothing;          // +0x9D8
    CCharClassQueenPlasmaArcAttack m_floor_single;   // +0xA60
    CCharClassQueenPlasmaArcAttack m_ceiling_single;   // +0xB08
    CCharClassQueenPlasmaArcAttack m_wall_up_single;   // +0xBB0
    CCharClassQueenPlasmaArcAttack m_wall_down_single;   // +0xC58
    CCharClassQueenPlasmaArcAttack m_ceiling_to_wall_single;   // +0xD00
    CCharClassQueenShortAssaultAttack m_short_assault_abuse;   // +0xDA8
    CCharClassQueenCrushingAttack m_crushing_abuse;  // +0xE30
    CCharClassQueenPlasmaArcAttack m_floor_to_wall_floor_goes;   // +0xEB8
    CCharClassQueenPlasmaArcAttack m_ceiling_to_wall_ceiling_goes;   // +0xF60
    CCharClassQueenPlasmaArcAttack m_floor_slow;     // +0x1008
    float m_arc_lasts = 20.0f;                       // +0x10B0, seconds
    float m_arc_goes_at = 800.0f;                    // +0x10B4, so fast
    float m_time_to_fail = 4.8f;                     // +0x10B8, seconds
    // +0x10BC not kept, 1 byte: 1, what 0x31D210 asks for
    float m_most_grappled = 5.0f;                    // +0x10C0, seconds
    float m_most_stun_damage = 300.0f;               // +0x10C4
    float m_most_stunned = 6.0f;                     // +0x10C8, seconds
    float m_least_camera_ahead = 1100.0f;            // +0x10CC
    float m_most_camera_ahead = 2900.0f;             // +0x10D0
    float m_camera_speed = 500.0f;                   // +0x10D4, both ways
    float m_camera_speed_back = 1000.0f;             // +0x10D8, which nothing found reads
    float m_inside_damage_every = 0.5f;              // +0x10DC, seconds
    float m_most_inside = 10.0f;                     // +0x10E0, seconds
    StringId m_death_camera{""};                     // +0x10E4
    StringId m_death_close_camera{""};               // +0x10E8
    float m_life_stagger_value = -1.0f;              // +0x10EC, what shows her life then
    float m_life_stagger_factor = -1.0f;             // +0x10F0
};

// Her fight isn't here yet: an entity gets no such part (make_component).
// Left out: her states, what hurts her and how much, her stagger and her death, the camera of the fight and what is inside her. vtable 0x006D0918
class CQueenAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1794;
    static CClass s_class;   // @ 0x00789F4C
    static void declare(Declare<CQueenAIComponent>& d);              // @ 0x0031B014
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x0031E474
    void pre_begin_play() override;                                  // her script makes the combos. @ 0x00319CC0
    void renew() override;                                           // @ 0x0031A994
    void put_away() override;                                        // @ 0x0031AB9C
    void step(float delta) override;                                 // @ 0x0031DF5C
    void attack_ended(const CAttack* attack) override;               // @ 0x003197DC
    void let_attack_go(bool given_up) override;                        // @ 0x0031AB24
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // @ 0x0031BE2C

    void reset_tile_group(float /*group*/);                          // of the level's blocks. Left out: what it does. @ 0x0031A518

    // What her script calls. Null for a combo that is there already.
    CTypedObject* create_combo(float stage, const char* name);       // @ 0x0031965C
    CTypedObject* add_combo_attack(float stage, const char* combo, const char* attack, CTypedObject* after);   // @ 0x00319E48

    const CCharClassQueenAIComponent& settings() const { return *static_cast<const CCharClassQueenAIComponent*>(own()); }

    CQueenCrushingAttack m_crushing;                 // +0xAC4, these as in the settings
    CQueenPlasmaArcAttack m_floor;                   // +0xADC
    CQueenPlasmaArcAttack m_floor_to_wall;           // +0xB7C
    CQueenPlasmaArcAttack m_ceiling;                 // +0xC1C
    CQueenPlasmaArcAttack m_ceiling_to_wall;         // +0xCBC
    CQueenPlasmaArcAttack m_wall_up;                 // +0xD5C
    CQueenPlasmaArcAttack m_wall_down;               // +0xDFC
    CQueenPlasmaBallsAttack m_plasma_balls;          // +0xE9C
    CQueenShakingJumpAttack m_shaking_jump;          // +0xEB0
    CQueenShakingJumpAttack m_shaking_jump_ceiling;  // +0xEC8
    CQueenRoarAttack m_roar;                         // +0xEE0
    CQueenShortAssaultAttack m_short_assault;        // +0xF3C
    CQueenWalkFrontAttack m_walk_front;              // +0xF54
    CQueenWalkBackAttack m_walk_back;                // +0xF6C
    CQueenNothingAttack m_nothing;                   // +0xF84
    CQueenPlasmaArcAttack m_floor_single;            // +0xFA0
    CQueenPlasmaArcAttack m_ceiling_single;          // +0x1040
    CQueenPlasmaArcAttack m_wall_up_single;          // +0x10E0
    CQueenPlasmaArcAttack m_wall_down_single;        // +0x1180
    CQueenPlasmaArcAttack m_ceiling_to_wall_single;  // +0x1220
    CQueenShortAssaultAttack m_short_assault_abuse;  // +0x12C0
    CQueenCrushingAttack m_crushing_abuse;           // +0x12D8
    CQueenPlasmaArcAttack m_floor_to_wall_floor_goes;   // +0x12F0
    CQueenPlasmaArcAttack m_ceiling_to_wall_ceiling_goes;   // +0x1390
    CQueenPlasmaArcAttack m_floor_slow;              // +0x1430
    std::vector<ObjectRef> m_arcs;                   // +0x14D4, her plasma arcs that are there
    ObjectRef m_balls;                               // +0x1514, her balls of plasma
    mutable QueenCombos m_combos;                    // +0x1518 to +0x16A4, +0x16A8 to +0x16B4, +0x16C0 to +0x16C4, +0x1778. Its choice changes it
    int32_t m_ahead = 0;                             // +0x16BC, 1 once she has walked ahead, 0 at the back of the room
    float m_camera_ahead = 0;                        // +0x1774, the fight's camera, of her
};

}  // namespace msr::game
