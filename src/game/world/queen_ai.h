// The AI of the Metroid Queen: her settings, her stages and staggers, what hurts her, and which attack comes next. docs/queen.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/numbered_states.h"
#include "game/base/string_id.h"
#include "game/world/ai_attack_component.h"
#include "game/reflection/class.h"
#include "game/world/boss_ai.h"
#include "game/world/queen_attacks.h"
#include "game/world/queen_combos.h"

namespace msr::game {

class CMorphBallMovement;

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
    bool m_shows_pull = true;                        // +0x10BC, with a camera of its own; no file sets it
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

// Her script makes her combos. She comes to her next stage with a stagger that puts her back to the end of the room, and near her end staggers once more: from then on a Power Bomb inside her kills her.
// Her mouth, which the Grapple Beam opens and which takes the ball in, is in queen_mouth.cpp.
// vtable 0x006D0918
class CQueenAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1794;
    static CClass s_class;   // @ 0x00789F4C
    static void declare(Declare<CQueenAIComponent>& d);              // @ 0x0031B014
    const CClass* get_class() const override { return &s_class; }

    CQueenAIComponent();                                             // @ 0x0031D070
    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x0031E474
    void pre_begin_play() override;                                  // her script makes the combos. @ 0x00319CC0
    void begin_play() override;                                      // no weapon does anything to a block from now on. @ 0x0031E2A8
    void renew() override;                                           // @ 0x0031A994
    void put_away() override;                                        // @ 0x0031AB9C
    void step(float delta) override;                                 // @ 0x0031DF5C
    HitResult met_hit(Hit& hit) override;                            // @ 0x0031E0C8
    void was_hurt(const Hit& hit) override;                          // @ 0x0031B3C8
    void died(const Hit& hit) override;                              // all that is hers goes with her, and the script begins the last scene. @ 0x0031D924
    void happened(int16_t kind, NamedValues* arguments) override;    // @ 0x0031B5D8
    bool flashes(float seconds) override;                            // not while the ball is inside her. @ 0x00319DEC
    void countered(CEntity& by) override;                            // she doesn't get free of that again for so long. @ 0x003198BC
    void took_life(float much, CEntity& of, const Hit& hit) override;   // @ 0x0031A56C
    void arc_took_life(float much, CEntity& of);                     // the same by one of her arcs, which are actors of their own. @ 0x0031D518
    void attack_ended(const CAttack* attack) override;               // @ 0x003197DC
    void let_attack_go(bool given_up) override;                        // @ 0x0031AB24
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // @ 0x0031BE2C

    // Her arcs of plasma, each once, and no fourth. Those that don't exist any more go from the list meanwhile.
    static constexpr size_t kMostArcs = 3;
    void arc_is_there(CTypedObject& arc);                            // @ 0x00319904
    void arc_is_gone(const CTypedObject& arc);                       // @ 0x0031A7D4
    // Beyond her place, where her throat begins.
    static constexpr float kMouthAhead = 0x1.12f5c2p+10f;   // 1099.84
    void pull_begins(CEntity& her) override;                         // @ 0x0031D210
    void pulled(CEntity& her, int32_t stage, int32_t before) override;   // @ 0x0031B2E8
    void pull_ends(CEntity& her, bool finished) override;            // @ 0x0031D648
    void push_away(float seconds, const CEntity& her, float& across) const override;   // who stands too near. @ 0x0031D8A0
    bool is_grappled() const override;                               // or stunned. @ 0x005AED3C
    bool is_in_pull() const { return m_states.now() == kGrappled; }  // @ 0x005AEF04
    bool is_stunned() const { return m_states.now() == kStunned; }   // @ 0x005AEF28
    void takes_in();                                                 // the ball that rolled into her mouth. @ 0x0031AABC

    void bomb_went_off_inside();                                     // at her heart, and hurt her. @ 0x0031B19C
    void power_bomb_went_off_inside();                               // the same of a Power Bomb. @ 0x0031D3F8

    void reset_tile_group(float group);                              // of the level's blocks. @ 0x0031A518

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
    enum State : uint32_t { kUsual = 1, kGrappled = 2, kStunned = 3, kNoState = 4 };
    NumberedStates<CQueenAIComponent, kNoState> m_states;   // +0xA84, and the three at +0x16F8. @ 0x0031D070
    Vector3 m_place{0, 0, 0};                        // +0x16C8, at the back of the room, where she began
    bool m_has_place = false;                        // +0x16D4
    float m_fails_for = 0;                           // +0x16D8, seconds left of an attack that was countered
    EntityHandle m_pulled_by;                        // +0x16DC
    // +0x16E0 not kept, 4 bytes: the action that the beam ended, which nothing reads
    float m_state_left = 0;                          // +0x16E4, seconds: until she breaks free, or is stunned no longer
    bool m_drags = false;                            // +0x16E8, Samus does, since she took her stand
    float m_dragged_for = 0;                         // +0x16EC, seconds; 0.2 without the stick pushed away, and she breaks free
    float m_stun_damage = 0;                         // +0x16F0, that she took while she was stunned
    // +0x16F4 not kept, 4 bytes: nothing reads it
    float m_camera_ahead = 0;                        // +0x1774, the fight's camera, of her
    EntityHandle m_inside;                           // +0x177C, the actor that is seen once the ball is inside her
    float m_hurts_in = 0;                            // +0x1780, seconds, whom she has inside
    float m_damage_inside = 0;                       // +0x1784, that she took with the ball inside
    float m_inside_for = 0;                          // +0x1788, seconds
    bool m_staggered_last = false;                   // +0x178C, near her end
    int32_t m_bites = 1;                             // +0x1790, since then

 protected:
    StringId angry_action() const override;          // the stagger. @ 0x005AEE28
    bool may_get_angry() const override;             // @ 0x005AED9C
    void got_angry() override;                       // @ 0x0031B904
    float life_gone() const override;                // @ 0x0031D754

 private:
    float factor(uint32_t kinds) const;              // of a hit's harm. In 0x0031BA20
    void stand_at(const Vector3& there);             // at once, and no part is told
    bool is_far_from_place() const;                  // 300 or more
    void end_combo(bool forgets_last);
    void end_stun();                                 // @ 0x0031A6F8
    // --- her mouth ---
    void begin_grappled();                           // @ 0x0031CF98
    void step_grappled(float delta);                 // @ 0x0031CD04
    void end_grappled();                             // @ 0x0031CCD0
    void begin_stunned();                            // @ 0x0031CD6C
    void step_stunned(float delta);                  // @ 0x0031BC88
    bool step_with_ball(float delta);                // that is inside her. Whether it is before her mouth again, as no stick brings it. @ 0x0031AD1C
    void break_free();                               // of the beam. @ 0x00319B6C
    CMorphBallMovement* hurt_inside();               // the beginning of 0x0031B19C and 0x0031D3F8
    void let_out(CMorphBallMovement& ball);          // a part of several
    enum class Inside { kNot, kThroat, kStomach };
    void show_inside(Inside how);                    // of her model and of the actor that is her inside. @ 0x0031CDD4
    void stagger_last();                             // the end of 0x0031B3C8, from 0x0031B444
};

// vtable 0x006D6474
class CQueenAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x00789FD8
    static void declare(Declare<CQueenAttackComponent>&) {}          // @ 0x0039C738
    const CClass* get_class() const override { return &s_class; }

    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // her arc has a harm of its own; and Samus looks to the left then. @ 0x0039C760, 0x0039C73C
    HitResult touched(CEntity& who, const Touch& touch, Collider* theirs, bool whatever) override;   // @ 0x0039C810
    // Her body throws Samus back also while nothing can hurt her, unless she can't be steered. In 0x0039C810
    bool throws_back(const CEntity& who, const Touch& touch) const;
};

}  // namespace msr::game
