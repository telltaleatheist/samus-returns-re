// The AI of Ridley: his settings, how he looks as he loses his life, and what hurts him. docs/ridley.md.
#pragma once
#include <cstdint>
#include <optional>

#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/reflection/class.h"
#include "game/world/ai_attack_component.h"
#include "game/world/boss_ai.h"
#include "game/world/ridley_attacks.h"
#include "game/world/ridley_fire.h"
#include "game/world/ridley_grab.h"
#include "game/world/ridley_tail.h"

namespace msr::game {

// vtable 0x006DC3FC
class CCharClassRidleyAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9BC;
    static CClass s_class;   // @ 0x0078B1E4
    static void declare(Declare<CCharClassRidleyAIComponent>& d);    // @ 0x003FFF2C
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyAIComponent() { m_follows = Follows::kGround; }  // @ 0x00401860
    void after_reading() override;                                   // @ 0x003FFF14
    void add_attacks() override;                                     // @ 0x003FF740, with 0x00400B88, 0x004010C0, 0x00400C90, 0x00400A38, 0x00400DF0, 0x003FFCBC, 0x003FFDF0, 0x003FF910, 0x00400F58, 0x003FFB88, 0x00400928 and 0x003FFA24
    void add_presets() override { m_presets += 3; }                  // his stages. @ 0x003FF890
    float preset_from(int32_t preset) const override;                // in 0x003FF890
    Bounds3 fight_box(const CEntity& own) const override;            // in the air down to the floor, as high as he flies; and higher during his sweep of fire. @ 0x005C3D84
    StringId turn_action(const CEntity& own) const override;         // @ 0x005C3CA4
    void chase_distances(const CEntity& own, float* least, float* most) const override;   // others in the air, and for a target that is high up. @ 0x005C3CD4

    float m_least_flying = 650.0f;                   // +0x194, how far from his target he flies
    float m_most_flying = 950.0f;                    // +0x198
    float m_least_flying_high = 850.0f;              // +0x19C, the same from one that is high up
    float m_most_flying_high = 1050.0f;              // +0x1A0
    float m_high_from = 800.0f;                      // +0x1A4, above the floor; lower than that a target is on the ground
    float m_flies_at = 650.0f;                       // +0x1A8, above the floor, at least
    // Seconds that he flies and that he walks, at least and at most, in his second stage and in his third.
    float m_least_flies_2 = 0;                       // +0x1AC
    float m_most_flies_2 = 0;                        // +0x1B0
    float m_least_walks_2 = 0;                       // +0x1B4
    float m_most_walks_2 = 0;                        // +0x1B8
    float m_least_flies_3 = 0;                       // +0x1BC
    float m_most_flies_3 = 0;                        // +0x1C0
    float m_least_walks_3 = 0;                       // +0x1C4
    float m_most_walks_3 = 0;                        // +0x1C8
    float m_walks_after_forced = 0;                  // +0x1CC, seconds at least, once a target that was high up had him fly
    float m_forced_after = 0.5f;                     // +0x1D0, seconds that it is high up
    float m_stage_2_from = 0.8f;                     // +0x1D4, the share of his life
    float m_stage_3_from = 0.5f;                     // +0x1D8
    float m_drained_first = 0.66f;                   // +0x1DC, the share of his third stage's life
    float m_drained_second = 0.33f;                  // +0x1E0
    float m_sweep_least_to_wall = 2500.0f;           // +0x1E4, his tail's sweep. Nothing found reads it
    float m_sweep_stops_from_wall = 1000.0f;         // +0x1E8
    float m_sweep_goes_past = 1200.0f;               // +0x1EC
    float m_shock_wave_radius = 250.0f;              // +0x1F0, of his advanced tail pricks
    float m_fire_balls_air_speed = 1250.0f;          // +0x1F4
    float m_fire_balls_ground_speed = 2000.0f;       // +0x1F8
    float m_grab_stops_from_wall = 1000.0f;          // +0x1FC
    float m_grab_goes_past = 1200.0f;                // +0x200
    float m_sweep_forced_from = 1000.0f;             // +0x204, so much life above his third stage's
    StringId m_hurt_sound_1{""};                     // +0x208
    StringId m_hurt_sound_2{""};                     // +0x20C
    float m_least_between_sounds = 3.0f;             // +0x210, seconds
    float m_most_between_sounds = 4.5f;              // +0x214
    CCharClassRidleyTailPricksAttack m_tail_pricks;  // +0x218
    CCharClassRidleyTailPricksAdvancedAttack m_tail_pricks_advanced;   // +0x2A8
    CCharClassRidleyCircularTailAttack m_circular_tail;   // +0x33C
    CCharClassRidleyTailSweepAttack m_tail_sweep;    // +0x3D8
    CCharClassRidleyFireBallsAttack m_fire_balls_air;   // +0x470
    CCharClassRidleyLandingAttack m_landing;         // +0x514
    CCharClassRidleyTakeOffAttack m_take_off;        // +0x5A4
    CCharClassRidleyGrabAttack m_grab;               // +0x634
    CCharClassRidleyFireBallsAttack m_fire_ball_ground;   // +0x6D0
    CCharClassRidleySwipeAttack m_swipe;             // +0x774
    CCharClassRidleyFireSweepAttack m_fire_sweep;    // +0x804
    CCharClassRidleyMegaSwipeAttack m_mega_swipe;    // +0x89C
    CCharClassRidleyStompAttack m_stomp;             // +0x92C
};

// Left out: what belongs to his death (the event 23 of 0x003486AC), and the camera that shows his next stage (the event 2 there; the AI counts its time instead). vtable 0x006D263C
class CRidleyAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD80;
    static CClass s_class;   // @ 0x0078B320
    static void declare(Declare<CRidleyAIComponent>&) {}             // @ 0x00348540
    const CClass* get_class() const override { return &s_class; }

    CRidleyAIComponent() = default;                                  // @ 0x0034AF84
    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x0034AB78
    void pre_begin_play() override;                                  // the colors that he has unhurt. @ 0x00347F54
    void begin_play() override;                                      // his room; and the Baby gets a size of its own. @ 0x0034A990
    void renew() override;                                           // @ 0x00348264
    void put_away() override;                                        // the Baby hangs on him no more. @ 0x00348348
    void step(float delta) override;                                 // @ 0x0034A15C
    HitResult met_hit(Hit& hit) override;                            // @ 0x0034A8D8
    void was_hurt(const Hit& hit) override;                          // the Baby may be about to drain him; and he cries now and then. @ 0x0034A65C
    void died(const Hit& hit) override;                              // the Baby's mind rests. @ 0x0034A0B0
    void happened(int16_t kind, NamedValues* arguments) override;    // @ 0x003486AC
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // a landing or a take-off that may come goes before all others, then his first sweep of fire, and the sweep of his tail that is due. @ 0x00349618
    void attack_begun(const CAttack& attack) override;               // the sweep that was due is made. @ 0x00348180
    bool goes_by_motion_speed() const override;                      // unless he walks. @ 0x005B2944
    bool flashes(float seconds) override;                            // @ 0x00348220
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // once she has countered him as the Baby drains him. @ 0x005B2A28, 0x005B2B70
    void hold_begins() override;                                     // he and Samus are seen near, so with their finer models. @ 0x00347ED8
    void hold_ends() override;                                       // @ 0x0034AE68

    // Twice in his third stage, as his life is down to a share of what he began it with. @ 0x005B2990
    enum class Drain : uint32_t { kNone = 0, kFirst = 1, kSecond = 2 };
    Drain next_drain() const;                        // that is due

    // He flies low, over a target that has been on the ground for longer than that. @ 0x005B2888
    bool can_come_down(float seconds) const;

    // One that stands for him in a scene looks as he does with what he has lost. @ 0x005B2B78
    void color_as_own(const CEntity& other) const;

    const CCharClassRidleyAIComponent& settings() const { return *static_cast<const CCharClassRidleyAIComponent*>(own()); }

    Collider* m_usual = nullptr;                     // +0xA88, on foot
    Collider* m_flying = nullptr;                    // +0xA8C
    Bounds2 m_room{{0, 0}, {0, 0}};                  // +0xA90, there left, floor, right, top
    // +0xAA0 not kept, 4 bytes: how he moved in the last step; nothing reads it
    // In the air or on foot, by turns from his second stage on.
    CEnemyMovement::State m_wants = CEnemyMovement::State::kFlying;   // +0xAA4, how he means to move
    float m_moves_so_for = 0;                        // +0xAA8, seconds
    float m_is_to_for = -1.0f;                       // +0xAAC, seconds after which he means to change; below 0: never
    bool m_forced_up = false;                        // +0xAB0, as his target is high up
    // +0xAB4 not kept, 4 bytes: nothing found reads it
    bool m_was_drained[2]{};                         // +0xAB8, by the Baby, for the first time and for the second
    float m_target_low_for = 0;                      // +0xABC, seconds
    float m_target_high_for = 0;                     // +0xAC0
    float m_target_stands_for = 0;                   // +0xAC4, it hasn't moved
    // +0xAC8 not kept, 4 bytes: seconds that he could have come down
    float m_not_down_for = 0;                        // +0xACC, seconds that he couldn't
    bool m_has_grabbed = false;                      // +0xAD0, he set out to
    bool m_has_swept_fire = false;                   // +0xAD1
    Vector3 m_babys_scale{0, 0, 0};                  // +0xAD4, before
    float m_shown_loss = 0;                          // +0xAE0, how much his colors show of what he has lost
    // Of two of his materials, as they are unhurt and as he is to look now.
    float m_unhurt[2][4]{};                          // +0xAE4 and +0xB04
    float m_colors[2][4]{};                          // +0xAF4 and +0xB14
    bool m_has_swept = false;                        // +0xB24, his tail, as he is forced to near the end of his second stage
    bool m_stage_was_seen = false;                   // +0xB25, the camera has shown his new stage
    float m_cries_again_in = 0;                      // +0xB28, seconds
    float m_flashes_for = 0;                         // +0xB2C, seconds left
    float m_flashed_for = 0;                         // +0xB30
    EntityHandle m_prick_wave;                       // +0xB34, the last of his advanced tail pricks
    CRidleyTailPricksAttack m_tail_pricks;           // +0xB38
    CRidleyTailPricksAdvancedAttack m_tail_pricks_advanced;   // +0xB60
    CRidleyCircularTailAttack m_circular_tail;       // +0xB88
    CRidleyTailSweepAttack m_tail_sweep;             // +0xBB4
    CRidleyFireBallsAttack m_fire_balls_air;         // +0xBE0
    CRidleyLandingAttack m_landing;                  // +0xC18
    CRidleyTakeOffAttack m_take_off;                 // +0xC40
    CRidleyGrabAttack m_grab;                        // +0xC68
    CRidleyFireBallsAttack m_fire_ball_ground;       // +0xC98
    CRidleySwipeAttack m_swipe;                      // +0xCD0
    CRidleyFireSweepAttack m_fire_sweep;             // +0xCF8
    CRidleyMegaSwipeAttack m_mega_swipe;             // +0xD30
    CRidleyStompAttack m_stomp;                      // +0xD58
    float m_shown_for = -1.0f;                       // ours alone: seconds that the camera would have shown his new stage; below 0 while it wouldn't

 protected:
    void preset_changed() override;                                  // an action begins, and Samus can't act nor be hurt. @ 0x00349C74
    void show_loss(bool anyway);                                     // or not while his action leaves his colors alone. @ 0x00349DE4
    void step_looks(float delta);                                    // his flash and his colors, in 0x0034A15C
    void ignored_changed() override;                                 // he stands where he is. @ 0x00348454

 private:
    void begin_stage();                                              // on the ground, from his second on; and the level's script hears of it. @ 0x00348544
    void go_over_to(CEnemyMovement::State way);                      // and he stays so for a time that is drawn. In 0x00348544 and 0x003486AC
    float seconds_for(CEnemyMovement::State way) const;              // -1 in his first stage. @ 0x005B2A30
    void step_target(float delta);                                   // where his target is, and for how long. @ 0x00349ABC
    void step_ways(float delta);                                     // whether he means to land or to take off. In 0x0034A15C
    void step_abuse();                                               // he turned round three times for a target under him or beside him. In 0x0034A15C
    bool sweep_is_due(int32_t preset) const;                         // his tail's, near the end of his second stage. In 0x0034A15C, 0x00349618
    void follow_up(NamedValues& arguments);                          // his attack goes on with another action. In 0x003486AC
    void shoot_after(NamedValues& arguments);                        // his attack gives way to his fire. In 0x003486AC
    void stomp_at_end();                                             // or to a stomp, where his room ends behind him. The same
    float factor(uint32_t kinds) const;                              // of a hit's harm. @ 0x003493E4
    void show_flash(bool on);                                        // @ 0x00347FB8
    void drain();                                                    // the scene of it, for where she is. In 0x003486AC
    void stand_here();                                               // his navigation has him stay. In 0x00348454 and 0x0034AE68
};

// The last boss that came out, if that is Ridley. 0x001208B0
const CRidleyAIComponent* ridley();

// vtable 0x006D75DC
class CRidleyAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x0078B3CC
    static void declare(Declare<CRidleyAttackComponent>&) {}         // @ 0x003AE0D8
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // not one that is held or about to be; and his claws take hold of her instead. @ 0x003AE150
};

}  // namespace msr::game
