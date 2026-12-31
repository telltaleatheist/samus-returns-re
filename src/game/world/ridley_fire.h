// Ridley's attacks with fire, and how his balls of it fly. docs/ridley.md, "His fire".
#pragma once
#include <cstdint>

#include "game/world/ridley_attacks.h"
#include "game/world/zeta_fire.h"

namespace msr::game {

class CLookAtPosControl;

// vtable 0x006DEA7C
class CCharClassRidleyFireBallsAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA4;
    static CClass s_class;   // @ 0x0078A3AC
    static void declare(Declare<CCharClassRidleyFireBallsAttack>&) {}   // @ 0x0042FFAC
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyFireBallsAttack() = default;                     // @ 0x0042FFB0

    enum class Balls : int32_t { kOneBig = 1, kThree = 2, kFive = 3 };
    // How his head may turn to his target, in radians: up, down, and a turn on top.
    float m_most_up = -1.57f;                        // +0x90
    float m_most_down = 1.57f;                       // +0x94
    float m_head_turned = 0;                         // +0x98
    Balls m_balls = Balls::kThree;                   // +0x9C
    float m_speed = 1250.0f;                         // +0xA0
};

// vtable 0x006DEAA4
class CCharClassRidleyFireSweepAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x98;
    static CClass s_class;   // @ 0x0078A438
    static void declare(Declare<CCharClassRidleyFireSweepAttack>&) {}   // @ 0x00430064
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyFireSweepAttack() { m_hears_actions = true; }    // @ 0x00430068

    int32_t m_least_sweeps = 3;                      // +0x90
    int32_t m_most_sweeps = 3;                       // +0x94
};

// Five balls out of the air, or a big one along the ground. vtable 0x006D768C
class CRidleyFireBallsAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x0078AAC8
    static void declare(Declare<CRidleyFireBallsAttack>&) {}         // @ 0x003AE72C
    const CClass* get_class() const override { return &s_class; }

    CRidleyFireBallsAttack() = default;                              // @ 0x003AEC40
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003AEC08
    void begins() override;                                          // @ 0x003AEBD4
    void ends() override;                                            // @ 0x003AEB58
    void event_148() override;                                       // first he aims, then he shoots, and the third time his head is free again. @ 0x003AE730
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // on the ground not for a ball well below him. @ 0x005BC508
    void distances(int32_t preset, float* least, float* most) const override;      // in the air farther off for a target near the end of his room. @ 0x005BC594

    const CCharClassRidleyFireBallsAttack* m_its_balls = nullptr;    // +0x24, its settings, if they are such
    bool m_looks = false;                            // +0x28, his head, to his target
    bool m_shoots_level = false;                     // +0x29
    bool m_has_shot = false;                         // +0x2A
    Vector3 m_at{0, 0, 0};                           // +0x2C, where his target was as he aimed

 private:
    CLookAtPosControl* neck() const;
    void shoot() const;                                              // @ 0x003AE378
    void shoot(const Vector3& from, const Vector3& way) const;       // one ball. @ 0x003AE940
    void let_go_of_head();
};

// Left out: that he makes none while the Baby is about to drain him (0x005B2990 in 0x003AECF8 and 0x005BC740), which it doesn't yet.
// He goes over the ground and spits straight down, again and again. vtable 0x006D76DC
class CRidleyFireSweepAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x0078AB54
    static void declare(Declare<CRidleyFireSweepAttack>&) {}         // @ 0x003AECF4
    const CClass* get_class() const override { return &s_class; }

    CRidleyFireSweepAttack() = default;                              // @ 0x003AF258
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003AF220
    void begins() override;                                          // @ 0x003AF198
    void step(float delta) override;                                 // @ 0x003AF0FC
    void event_148() override;                                       // a ball leaves his mouth. @ 0x003AEEBC
    bool action_ended(const Action& ended) override;                 // once more, or he is through with it. @ 0x003AECF8
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BC740
    void distances(int32_t, float* least, float* most) const override { *least = *most = m_far; }   // @ 0x005BC868

    const CCharClassRidleyFireSweepAttack* m_its_sweep = nullptr;    // +0x24, its settings, if they are such
    int32_t m_sweeps = 0;                            // +0x28, begun so far
    int32_t m_all_sweeps = 0;                        // +0x2C, so many it is to be
    float m_far = kUsual;                            // +0x30, how far from his target he is to be now
    float m_wants_far = kUsual;                      // +0x34, that goes to this

 private:
    static constexpr float kUsual = 380.0f;
    float wanted() const;                                            // by where she is in his room, and how she moves. @ 0x005BC87C
    bool she_gets_away() const;                                      // hanging on a wall as a ball, or high up in a Space Jump. In 0x003AECF8, 0x005BC740
};

// vtable 0x006DF1AC
class CCharClassRidleyFireBallMovement : public CCharClassZetaFireBallMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x78;
    static CClass s_class;   // @ 0x00794014
    static void declare(Declare<CCharClassRidleyFireBallMovement>&) {}   // @ 0x00433004
    const CClass* get_class() const override { return &s_class; }
};

// The Zeta's, with a sound of its own; whom it hurts is turned to face him. vtable 0x006D8798
class CRidleyFireBallMovement : public CZetaFireBallMovement {
 public:
    static CClass s_class;   // @ 0x00794094
    static void declare(Declare<CRidleyFireBallMovement>&) {}        // @ 0x003BA550
    const CClass* get_class() const override { return &s_class; }

    bool hit_entity(const Touch& touch, CEntity& whom) override;     // with what 0x003BA440 and 0x003BA600 do. @ 0x003BA49C
    bool hit_wall(const Touch& touch) override;                      // @ 0x003BA554
};

// vtable 0x006E007C
class CCharClassRidleyFireSweepBallMovement : public CCharClassZetaFireBallMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x7C;
    static CClass s_class;   // @ 0x00794120
    static void declare(Declare<CCharClassRidleyFireSweepBallMovement>& d);   // @ 0x004484F4
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyFireSweepBallMovement() = default;               // @ 0x0044855C

    StringId m_shock_wave_effect{""};                // +0x78
};

// It goes through whom it hurts, and from where it meets the ground a wave of fire runs to both sides. vtable 0x006DD5F4
class CRidleyFireSweepBallMovement : public CZetaFireBallMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x358;
    static CClass s_class;   // @ 0x007941A0
    static void declare(Declare<CRidleyFireSweepBallMovement>&) {}   // @ 0x0041AC38
    const CClass* get_class() const override { return &s_class; }

    CRidleyFireSweepBallMovement() = default;                        // @ 0x0041AFA8
    ~CRidleyFireSweepBallMovement() override;                        // @ 0x0041AFD8
    void pre_begin_play() override;                                  // @ 0x0041AB94
    void renew() override;                                           // @ 0x0041ABFC
    bool hit_entity(const Touch& touch, CEntity& whom) override;     // @ 0x0041AC14
    bool hit_wall(const Touch& touch) override;                      // @ 0x0041AC3C

    // +0x34C not kept, 4 bytes: its settings once more (0x0041AF90)
    bool m_has_burst = false;                        // +0x350
    StringId m_made_ahead{""};                       // +0x354, the effect that is kept ready for it
};

}  // namespace msr::game
