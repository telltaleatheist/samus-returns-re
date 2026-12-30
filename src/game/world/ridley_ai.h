// The AI of Ridley: his settings, how he looks as he loses his life, and what hurts him. docs/ridley.md.
#pragma once
#include <cstdint>
#include <optional>

#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/reflection/class.h"
#include "game/world/ai_attack_component.h"
#include "game/world/boss_ai.h"

namespace msr::game {

// Left out: his thirteen attacks (0x003FF740), and that the fight's camera sees higher during his sweep of fire. vtable 0x006DC3FC
class CCharClassRidleyAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9BC;
    static CClass s_class;   // @ 0x0078B1E4
    static void declare(Declare<CCharClassRidleyAIComponent>& d);    // @ 0x003FFF2C
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyAIComponent() { m_follows = Follows::kGround; }  // @ 0x00401860
    void after_reading() override;                                   // @ 0x003FFF14
    void add_presets() override { m_presets += 3; }                  // his stages. @ 0x003FF890
    float preset_from(int32_t preset) const override;                // in 0x003FF890
    Bounds3 fight_box(const CEntity& own) const override;            // in the air down to the floor, as high as he flies. @ 0x005C3D84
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
    float m_sweep_least_to_wall = 2500.0f;           // +0x1E4, his tail's sweep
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
    // +0x218 not kept, 1956 bytes: his attacks
};

// Left out: his attacks and what has him land and take off (in 0x0034A15C, 0x00349618), what his actions' other events do (in 0x003486AC), his action for a new stage and what follows it (in 0x00349C74, 0x00348544),
// that the Baby drains him (in 0x0034A65C), and that Samus holds him (0x00347ED8, 0x0034AE68). vtable 0x006D263C
class CRidleyAIComponent : public CBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD80;
    static CClass s_class;   // @ 0x0078B320
    static void declare(Declare<CRidleyAIComponent>&) {}             // @ 0x00348540
    const CClass* get_class() const override { return &s_class; }

    CRidleyAIComponent() = default;                                  // @ 0x0034AF84
    void pre_begin_play() override;                                  // the colors that he has unhurt. @ 0x00347F54
    void begin_play() override;                                      // his room; and the Baby gets a size of its own. @ 0x0034A990
    void renew() override;                                           // @ 0x00348264
    void put_away() override;                                        // the Baby hangs on him no more. @ 0x00348348
    void step(float delta) override;                                 // @ 0x0034A15C
    HitResult met_hit(Hit& hit) override;                            // @ 0x0034A8D8
    void was_hurt(const Hit& hit) override;                          // he cries now and then. @ 0x0034A65C
    void died(const Hit& hit) override;                              // the Baby's mind rests. @ 0x0034A0B0
    void happened(int16_t kind, NamedValues* arguments) override;    // his turn is over: he looks straight to his side; his colors come back. @ 0x003486AC
    bool goes_by_motion_speed() const override;                      // unless he walks. @ 0x005B2944
    bool flashes(float seconds) override;                            // @ 0x00348220

    const CCharClassRidleyAIComponent& settings() const { return *static_cast<const CCharClassRidleyAIComponent*>(own()); }

    Collider* m_usual = nullptr;                     // +0xA88, on foot
    Collider* m_flying = nullptr;                    // +0xA8C
    Bounds2 m_room{{0, 0}, {0, 0}};                  // +0xA90, there left, floor, right, top
    Vector3 m_babys_scale{0, 0, 0};                  // +0xAD4, before
    float m_shown_loss = 0;                          // +0xAE0, how much his colors show of what he has lost
    // Of two of his materials, as they are unhurt and as he is to look now.
    float m_unhurt[2][4]{};                          // +0xAE4 and +0xB04
    float m_colors[2][4]{};                          // +0xAF4 and +0xB14
    float m_cries_again_in = 0;                      // +0xB28, seconds
    float m_flashes_for = 0;                         // +0xB2C, seconds left
    float m_flashed_for = 0;                         // +0xB30

 protected:
    void preset_changed() override;                                  // @ 0x00349C74
    void show_loss(bool anyway);                                     // or not while his action leaves his colors alone. @ 0x00349DE4
    void step_looks(float delta);                                    // his flash and his colors, in 0x0034A15C
    void ignored_changed() override;                                 // he stands where he is. @ 0x00348454

 private:
    float factor(uint32_t kinds) const;                              // of a hit's harm. @ 0x003493E4
    void show_flash(bool on);                                        // @ 0x00347FB8
};

// The last boss that came out, if that is Ridley. 0x001208B0
const CRidleyAIComponent* ridley();

// Left out: that his grab takes hold of her in place of hurting her (in 0x003AE150). vtable 0x006D75DC
class CRidleyAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x0078B3CC
    static void declare(Declare<CRidleyAttackComponent>&) {}         // @ 0x003AE0D8
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // not one that is held or about to be. @ 0x003AE150
};

}  // namespace msr::game
