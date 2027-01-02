// The AI of a Zeta Metroid. docs/zeta.md.
#pragma once
#include <bit>
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/world/animation_component.h"
#include "game/world/boss_ai.h"
#include "game/world/zeta_attacks.h"
#include "game/world/zeta_fire.h"
#include "game/world/zeta_movement.h"

namespace msr::game {

// vtable 0x006DA244
class CCharClassZetaAIComponent : public CCharClassBossAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x5C4;
    static CClass s_class;   // @ 0x0078D038
    static void declare(Declare<CCharClassZetaAIComponent>& d);      // @ 0x003D4BB8
    const CClass* get_class() const override { return &s_class; }

    void after_reading() override;                                   // @ 0x003D4BA0
    void add_attacks() override;                                     // @ 0x003D450C
    void name_death_cameras() override;                              // @ 0x003D5018
    void add_presets() override { ++m_presets; }                     // it fights in one way until it dies. @ 0x003D46F4
    // Its arena too, from the floor to the ceiling. @ 0x005C0480
    Bounds3 fight_box(const CEntity& own) const override;
    StringId turn_action(const CEntity& own) const override;         // none on a wall. @ 0x005C0370
    bool ignores(const CEntity& own, const Hit& hit) const override;   // @ 0x005C03C4
    Struck struck(const CEntity&) const override { return Struck::kBlocked; }   // @ 0x005C0478
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;       // its fire doesn't throw it. @ 0x005C05E4

    StringId m_death_camera;                         // +0x194
    StringId m_death_close_camera;                   // +0x198
    StringId m_bouncing_fire_ball;                   // +0x19C, an actor's name, as the next two
    StringId m_fire_ball;                            // +0x1A0
    StringId m_fire_ball_arc;                        // +0x1A4
    bool m_is_evolved = false;                       // +0x1A8
    CCharClassZetaCloseFireAttack m_close_fire;      // +0x1AC
    CCharClassZetaBiteAttack m_bite;                 // +0x23C
    CCharClassZetaJumpAttack m_jump;                 // +0x2D4
    CCharClassZetaGroundFireBurstAttack m_ground_burst;   // +0x364
    CCharClassZetaFireBurstAttack m_burst;           // +0x414
    CCharClassZetaFireArcAttack m_arc;               // +0x4A4
    CCharClassZetaBouncingFireAttack m_bouncing;     // +0x534
};

// Where it goes from one surface to another, and how many attacks it makes on each, are numbers for its tree: it writes them where that looks.
// The Grapple Beam at its core pulls it: from the floor it only stands up to that, from a wall or the ceiling it falls and lies stunned.
// Balls of fire that bounce exhaust it for a time, in which that beam holds it longer.
// vtable 0x006CFDB8
class CZetaAIComponent : public CBossAIComponent,    // +0x00
                         public ActionEndListener {   // +0xBA0, there three words
 public:
    using Surface = CZetaMovement::Surface;
    static constexpr uint32_t k3dsSize = 0x130C;
    static CClass s_class;   // @ 0x0078D328
    static void declare(Declare<CZetaAIComponent>& d);               // @ 0x002FBEF0
    const CClass* get_class() const override { return &s_class; }

    CZetaAIComponent() { m_tells_point = false; }                    // @ 0x00300018
    void take_settings(CCharClassComponent* its, bool its_own) override;   // @ 0x002FFDB0
    void renew() override;                                           // @ 0x002FBDFC
    void begin_play() override;                                      // it looks its arena up. @ 0x002FFAF8
    void step(float delta) override;                                 // @ 0x002FF088
    HitResult met_hit(Hit& hit) override;                            // only its core and its mouth take part of a shot, there times a number of their own. @ 0x002FF808, 0x002FC21C
    void died(const Hit& hit) override;                              // @ 0x002FF000
    void attack_begun(const CAttack& attack) override;               // @ 0x002FBB8C
    void attack_ended(const CAttack* attack) override;               // @ 0x002FBA60
    void order_attacks(AttackAsked& asked, int32_t preset, bool by_distance) const override;   // @ 0x002FC87C
    bool may_be_held(const Grab&, const CEntity&) const override { return true; }   // @ 0x005ACBF0
    bool may_be_held_by(const Hit& hit) const override;              // hit at its core. @ 0x005ACC54
    void happened(int16_t kind, NamedValues* arguments) override;    // its action may end the beam's hold. @ 0x002FC1C4
    void pull_begins(CEntity& her) override;                         // @ 0x002FE2DC
    void pulled(CEntity& her, int32_t stage, int32_t before) override;   // @ 0x002FC0C8
    void pull_ends(CEntity& her, bool finished) override;            // @ 0x002FEA48
    bool is_grappled() const override { return m_grapple != Grapple::kFree; }   // @ 0x005ACA44
    bool action_ended(const Action& ended) override;                 // it has fallen. @ 0x002FC048
    void hold_ends() override;                                       // for a time it means to go to the ceiling and to stay there. @ 0x002FFFE8

    // Which way it means to go.
    enum class Means : int32_t { kNothing, kUsual = 1, kToFloor = 2, kToCeiling = 3 };
    void mean(Means to);                                             // @ 0x002FE554

    // What the Grapple Beam does to it. The original has an object for each, +0xB10 to +0xB9F, and one that goes from one to the next, +0xA84. @ 0x002FDB04
    enum class Grapple : int32_t { kFree = 1, kIsPulled = 2, kFalls = 3, kLies = 4 };
    void change(Grapple to);                                         // @ 0x006A68DC

    // How many it made on the surface that it is on now; of those with fire that only the ceiling has; and of its bursts. @ 0x002FEF2C, 0x002FEFC8, 0x002FEFE4
    int32_t attacks_here();
    int32_t fires_here();
    int32_t bursts_here();

    void begin_exhaustion(float seconds);                            // @ 0x002FEC2C
    void end_exhaustion();                                           // and with it her pull, and its balls. @ 0x002FEC4C
    void let_ball_bounce(const Vector3& from, const Vector3& way);   // one more. @ 0x002FCBD4, and in 0x003BDBB4
    void end_balls(float seconds);                                   // those that bounce; it isn't exhausted any more either. @ 0x002FE878

    // How she keeps out of its reach, a bit for each: in a Space Jump's spin for longer than a second, on what is above her as a Spider Ball for longer than two, or hanging. @ 0x005ACB14
    enum : uint32_t { kSpaceJumps = 2, kSpiderBall = 4, kHangs = 8 };
    uint32_t her_ways() const;

    bool is_near_its_floor(const Touch& touch) const;   // that ground below someone. @ 0x005ACBF8

    const CCharClassZetaAIComponent& settings() const { return *static_cast<const CCharClassZetaAIComponent*>(own()); }
    static bool is_open(const StringId& part);                       // that kind of its colliders: one of three at its core, or its mouth

    Grapple m_grapple = Grapple::kFree;              // +0xA8C, that object there
    Surface m_surface = Surface::kNone;              // +0xAC4, that it was on when it last looked
    int32_t m_attacks_here = 0;                      // +0xAC8, on that surface
    int32_t m_fires_here = 0;                        // +0xACC, on that surface
    int32_t m_bursts_here = 0;                       // +0xAD0
    float m_since_attack_here = 0;                   // +0xAD4, seconds on that surface, but for those in which it couldn't
    int32_t m_fired = 0;                             // +0xAD8, as m_fires_here, since it is there
    // +0xADC not kept, 4 bytes: a flag for other numbers on the ceiling, which nothing sets
    Bounds2 m_arena;                                 // +0xAE0
    StringId m_arena_shape{""};                      // +0xAF0, the level's, that a script names
    Means m_means = Means::kNothing;                 // +0xAF4
    float m_means_for = -1.0f;                       // +0xAF8, seconds left; 0 or less: for good
    EntityHandle m_puller;                           // +0xAFC, whose beam it is
    StringId m_action_before{""};                    // +0xB00, that it was at as she began to pull
    float m_grapple_seconds = 0;                     // +0xB04, left until it breaks away, or gets up
    bool m_is_dragged = false;                       // +0xB08, she pulls harder
    float m_dragged_for = 0;                         // +0xB0C, seconds
    ObjectRef m_listened;                            // +0xBAC, the animation part that tells it
    bool m_exhausted = false;                        // +0xBB0
    float m_exhausted_for = -1.0f;                   // +0xBB4, seconds left
    std::vector<EntityHandle> m_balls;               // +0xBB8, those that bounce; there with a fixed room for eight
    StringId m_last_bite{""};                        // +0xBDC, the action with which its last one began
    CZetaBiteAttack m_bite;                          // +0xBE0
    CZetaCloseFireAttack m_close_fire;               // +0xBF8
    CZetaJumpAttack m_jump;                          // +0xC10
    CZetaFireBurstAttack m_burst;                    // +0xC38
    CZetaGroundFireBurstAttack m_ground_burst;       // +0xF30
    CZetaFireArcAttack m_arc;                        // +0x1234
    CZetaBouncingFireAttack m_bouncing;              // +0x12D4
    bool m_fires_up = false;                         // +0x1304, a fountain of fire, after she let go
    float m_fires_up_for = 0;                        // +0x1308, seconds

 protected:
    void preset_changed() override;                                  // @ 0x002FE12C
    StringId angry_action() const override;                          // which no file asks for. @ 0x005ACAA4

 private:
    void listen_to(CAnimationComponent* animation);
    bool holds_out() const { return m_exhausted && !(std::bit_cast<int32_t>(m_exhausted_for) < 0x3F800000); }   // too weak to break away
    void begin_pulled();                                             // @ 0x002FCE20
    void begin_fall();                                               // @ 0x002FC894
    void step_grapple(float delta);                                  // @ 0x002FCB54, 0x002FC824
    void break_away(bool late) const;                                // @ 0x002FBA94
    void get_up();                                                   // @ 0x002FBC94
    const CZetaMovement* movement() const;
    void look_at_surface(float delta);                               // @ 0x002FBF44
    void write_chances(const float (&four)[4]);                      // for its tree. In 0x002FE554
    void write_attacks();                                            // @ 0x002FCF5C
    void step_abuse();                                               // in 0x002FF088
    bool is_abused() const;                                          // she stays where nothing on the floor gets at her
};

}  // namespace msr::game
