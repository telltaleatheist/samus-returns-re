// The AI of a halzyn, which flies along a path of its level, and its two attacks: it stomps down on Samus, or up at her. docs/ai.md, "The halzyn".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// Its settings, which its AI's fill (0x003FE47C). vtable 0x006DC304
class CCharClassHalzynStompAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static CClass s_class;   // @ 0x007869D8
    static void declare(Declare<CCharClassHalzynStompAttack>&) {}    // @ 0x003FEAC8
    const CClass* get_class() const override { return &s_class; }

    float m_reach = 100.0f;                          // +0x84, how far to the side its target may be
    float m_estimated = 0;                           // +0x88, how much farther than it the target may get to be by the time that it comes there
    // +0x8C not kept, 4 bytes: the AI's m_least_height, which nothing found reads there. +0x90 not kept, 12 bytes: always 0
    bool m_is_down = false;                          // +0x9C, else up
    StringId m_end{""};                              // +0xA0, the action when it hits the ground, or the ceiling
    StringId m_stop{""};                             // +0xA4, and when it is too far
    float m_most = -1.0f;                            // +0xA8, how far it goes; below 0 for any
};

// It goes where its actions move it, until something stops it, and then back to where it began. vtable 0x006D1E7C
class CHalzynStompAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x00786A64
    static void declare(Declare<CHalzynStompAttack>&) {}             // @ 0x00334034
    const CClass* get_class() const override { return &s_class; }

    CHalzynStompAttack() = default;                                  // @ 0x00334354
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0033431C
    void begins() override;                                          // @ 0x0033427C
    void step(float delta) override;                                 // @ 0x003340F4
    // Down when she is below and near, up when she is above it and hangs, or holds on as the Spider Ball. @ 0x005B0CF0
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void met(CEntity& own, const Touch& touch) override;             // @ 0x00334038

    const CCharClassHalzynStompAttack* m_its_own = nullptr;          // +0x10
    Vector3 m_from{0, 0, 0};                         // +0x14, where it began
    bool m_goes_back = false;                        // +0x20

 private:
    void go_back();                                  // @ 0x00333F6C
    bool may_go_down(const CEntity& target) const;
    bool may_go_up(const CEntity& target) const;
};

// vtable 0x006DC2A4
class CCharClassHalzynAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x29C;
    static CClass s_class;   // @ 0x00786AF0
    static void declare(Declare<CCharClassHalzynAIComponent>& d);    // @ 0x003FE85C
    const CClass* get_class() const override { return &s_class; }

    CCharClassHalzynAIComponent() { m_follows = Follows::kGround; }  // though it flies. @ 0x003FE7C8
    void set_defaults() override;                                    // @ 0x003FE45C
    void add_presets() override { ++m_presets; }                     // @ 0x003FE724
    void add_attacks() override;                                     // @ 0x003FE47C
    // Its arms keep off what hits them, or anything but its body. @ 0x005C3A2C
    bool ignores(const CEntity& own, const Hit& hit) const override;
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C3AF4

    float m_farthest_stomp = -1.0f;                  // +0x124, which nothing found reads: a stomp goes 1000 at most
    float m_reach = 100.0f;                          // +0x128
    float m_estimated = 50.0f;                       // +0x12C
    float m_least_height = 0;                        // +0x130, which nothing found reads
    // +0x134 not kept, 16 bytes: 0 from the start
    CCharClassHalzynStompAttack m_down;              // +0x144
    CCharClassHalzynStompAttack m_up;                // +0x1F0
};

// vtable 0x006D1D08
class CHalzynAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x930;
    static CClass s_class;   // @ 0x00786B7C
    static void declare(Declare<CHalzynAIComponent>&) {}             // @ 0x00333C54
    const CClass* get_class() const override { return &s_class; }

    void pre_begin_play() override;                                  // @ 0x00333A64
    bool goes_by_motion_speed() const override;                      // while it flies. @ 0x005B0CB8
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x00333E40
    // How far past it, by left and right, who is `there` and goes that fast will be when a stomp up comes to that height; below 0 before it. @ 0x00333C58
    float estimate(const Vector3& there, const Vector3& speed) const;
    // Its target sticks out past an end of its path, and is over or under both that end and itself. @ 0x00333CE0
    bool target_is_past_end() const;

    // +0x8D8 not kept, 4 bytes: its settings once more
    float m_seconds_before = 0;                      // +0x8DC, how long the action before a stomp up takes
    float m_up_before = 0;                           // +0x8E0, how far that goes up
    float m_up_a_second = 0;                         // +0x8E4, how fast the stomp then does
    CHalzynStompAttack m_down;                       // +0x8E8
    CHalzynStompAttack m_up;                         // +0x90C
};

}  // namespace msr::game
