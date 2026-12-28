// The AI of a glowfly, a bug that carries a bomb on its back, and of the one in the tunnels. docs/ai.md, "The glowfly".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/attack_settings.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

class CFXComponent;
struct HeldEffect;

// vtable 0x006DE374
class CCharClassGlowflyExplodeAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00785C1C
    static void declare(Declare<CCharClassGlowflyExplodeAttack>&) {}   // @ 0x0042C94C
    const CClass* get_class() const override { return &s_class; }
    CCharClassGlowflyExplodeAttack() = default;                      // @ 0x0042C950

    float m_bursts_within = 200.0f;                  // +0x84, of its target
    float m_unseen_most = 2.0f;                      // +0x88, seconds, until it walks again
    float m_unreached_most = 2.0f;                   // +0x8C, seconds, until it bursts where it is
    float m_seen_first = 0;                          // +0x90, seconds that it must have been on the screen; the original leaves it unset until its AI's settings do
};

// It runs after its target, turning to it first, and bursts beside it, where something stops it, or when it can't get there. vtable 0x006D5F98
class CGlowflyExplodeAttack : public CAttack,        // +0x00
                              public StepListener {  // +0x18, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x00785CA8
    static void declare(Declare<CGlowflyExplodeAttack>&) {}          // @ 0x00397238
    const CClass* get_class() const override { return &s_class; }
    CGlowflyExplodeAttack() = default;                               // @ 0x00397BB0
    ~CGlowflyExplodeAttack() override;                               // @ 0x00397C18, 0x00397C08

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00397B78
    void begins() override;                                          // @ 0x00397744
    void step(float delta) override;                                 // @ 0x0039729C
    void ends() override;                                            // @ 0x00397240
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BB350
    void stepped(How how) override;                                  // @ 0x003971BC

    // +0x10 not kept, 8 bytes: handles to its creature's AI and animation
    ObjectRef m_moves;                               // +0x24, the movement that it listens to
    const CCharClassGlowflyExplodeAttack* m_its_own = nullptr;   // +0x28
    float m_unseen_for = 0;                          // +0x2C, seconds
    float m_unreached_for = 0;                       // +0x30
    bool m_turns = false;                            // +0x34, first

 private:
    void burst() const;                              // by its action. In all of them
};

// vtable 0x006DCD98
class CCharClassGlowflyAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1E8;
    static CClass s_class;   // @ 0x00785D48
    static void declare(Declare<CCharClassGlowflyAIComponent>& d);   // @ 0x00411A18
    const CClass* get_class() const override { return &s_class; }
    CCharClassGlowflyAIComponent() { m_follows = Follows::kWalls; }  // @ 0x0041196C
    void set_defaults() override { CCharClassBehaviorTreeAIComponent::set_defaults(); }   // @ 0x004118C4
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x004118C8
    void add_attacks() override;                                     // @ 0x00411CA8
    Struck struck(const CEntity& own) const override;                // and dead by that it is as if a blow had done it. @ 0x005C4DBC
    float burst_damage() const;                                      // @ 0x005C4DA8

    float m_burst_radius = 500.0f;                   // +0x124
    float m_sight_x = 0;                             // +0x128, where the line to its target ends for its attack, beside the target's place; 0 in the game's files
    float m_sight_y = 0;                             // +0x12C
    float m_bursts_within = 200.0f;                  // +0x130, of its target
    float m_unseen_most = 2.0f;                      // +0x134, seconds
    float m_unreached_most = 4.0f;                   // +0x138, seconds
    float m_seen_first = 1.0f;                       // +0x13C, seconds
    String m_damage{""};                             // +0x140, a tunable number's name
    CCharClassGlowflyExplodeAttack m_explode;        // +0x154
};

// vtable 0x006D3810
class CGlowflyAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x938;
    static CClass s_class;   // @ 0x00785E60
    static void declare(Declare<CGlowflyAIComponent>&) {}            // @ 0x003679A4
    const CClass* get_class() const override { return &s_class; }
    CGlowflyAIComponent() = default;                                 // @ 0x003680AC
    ~CGlowflyAIComponent() override;                                 // @ 0x003681D8, 0x003680FC

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0036802C
    void begin_play() override;                                      // @ 0x00368000
    void renew() override;                                           // @ 0x0036792C
    void put_away() override;                                        // @ 0x00367944
    void step(float delta) override;                                 // whom its bomb touches sets it off. @ 0x00367DB0
    void happened(int16_t kind, NamedValues* arguments) override;    // @ 0x00367BA4
    void on_ground_again() override;                                 // it bursts where it fell to. @ 0x00367F54
    void push_begins(CEntity& by) override;                          // @ 0x00367094
    float path_distance(bool only_ahead, bool unreached_too) const override { return path_distance_to_feet_or_top(only_ahead, unreached_too); }   // @ 0x005B6750

    void leave_nothing() const;                      // from now on. @ 0x00366F2C
    void burst();                                    // it hurts Samus within its radius, and lights up. @ 0x003670EC

    // +0x8D8 not kept, 8 bytes: handles to its frozen part and to its bomb's collider (0x003677E4, 0x00366F78)
    bool m_bursts = false;                           // +0x8E0, or is about to: it doesn't freeze any more
    const CCharClassGlowflyAIComponent* m_its_own = nullptr;   // +0x8E4
    CGlowflyExplodeAttack m_explode;                 // +0x8E8
    bool m_was_bursting = false;                     // +0x920, as it was pushed, which it goes on with after that
    int32_t m_burst_frame = 0;                       // +0x924
    float m_light_grows = 0;                         // +0x928, in a second
    float m_light_size = 0;                          // +0x92C
    HeldEffect* m_light = nullptr;                   // +0x930
    float m_light_left = -1.0f;                      // +0x934, seconds; below 0: it is out

 private:
    bool touches_target() const;                     // its bomb. @ 0x00367C44
    void burst_at_once();                            // @ 0x003679A8
    void put_out_light();
};

// One that runs from hole to hole through tunnels, and has two to choose between. vtable 0x006DA6D4. Left out: a second attack of the same kind (+0x940), which its AI doesn't have among its attacks.
class CGlowflyPuzzleAIComponent : public CGlowflyAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x9B4;
    static CClass s_class;   // @ 0x00786084
    static void declare(Declare<CGlowflyPuzzleAIComponent>&) {}      // @ 0x003D884C
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // where its two holes are. @ 0x003D8CC4
    void find_path_along_ground() override;                          // and which one it gets to first, on that path. @ 0x003D8908
    bool is_past_hole() const;                                       // or no farther from it than 55. @ 0x003D8850

    // +0x938 not kept, 4 bytes: a handle to its movement (0x003D8714)
    // +0x978 not kept, 1 byte: whether the first is there, which nothing found reads
    Vector3 m_hole{0, 0, 0};                         // +0x97C
    bool m_has_second = false;                       // +0x988
    Vector3 m_second_hole{0, 0, 0};                  // +0x98C
    // +0x998 not kept, 1 byte: false
    int32_t m_hole_line = -1;                        // +0x99C, of its path, where it goes in
    float m_hole_along = 0;                          // +0x9A0, how far from the beginning of that line, as it looks
    // +0x9A4 not kept, 12 bytes: the place on its path that is nearest to its hole
    bool m_knows_hole = false;                       // +0x9B0
};

}  // namespace msr::game
