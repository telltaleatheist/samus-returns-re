// The AI of a gullugg, and its one attack: it dives at Samus. docs/attacks.md, "The gullugg's dive".
#pragma once
#include <cstdint>

#include "game/math/vector2.h"
#include "game/world/ai_component.h"
#include "game/world/attack_settings.h"
#include "game/world/enemy_movement.h"

namespace msr::game {

// vtable 0x006DC1F4
class CCharClassGulluggDiveAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x00786458
    static void declare(Declare<CCharClassGulluggDiveAttack>&) {}              // @ 0x003FDC58
    const CClass* get_class() const override { return &s_class; }
};

// First an action shows which way it will go, then it flies straight to where Samus was as it began, or until something stops it. vtable 0x006D1AF8
class CGulluggDiveAttack : public CAttack,           // +0x00
                           public StepListener {        // +0x34, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x007864E4
    static void declare(Declare<CGulluggDiveAttack>&) {}                       // @ 0x00330540
    const CClass* get_class() const override { return &s_class; }

    CGulluggDiveAttack() = default;                                            // @ 0x00330F18
    CGulluggDiveAttack(const CGulluggDiveAttack&) = delete;
    ~CGulluggDiveAttack() override { listen_to(nullptr); }                     // @ 0x00330FF0

    void take_settings(const CCharClassAttack* its) override;                  // @ 0x00330EE0
    void begins() override;                                                    // @ 0x00330B9C
    void step(float delta) override;                                           // @ 0x00330914
    void ends() override;                                                      // @ 0x0033079C
    // Not while it is on its way to its path, nor when a wall is between it and Samus. @ 0x005B0408
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void met(CEntity& own, const Touch& touch) override;                       // @ 0x00330544
    StringId action(CEntity& own) const override;                              // by where Samus is. @ 0x005B05E4
    void stepped(How how) override;                          // @ 0x00330520

    const CCharClassGulluggDiveAttack* m_its_own = nullptr;   // +0x10, its settings, if they are such
    Vector3 m_from{0, 0, 0};                         // +0x18, where it began
    Vector3 m_to{0, 0, 0};                           // +0x24
    int32_t m_phase = 0;                             // +0x30: 0 it shows that it will, 1 it dives
    ObjectRef m_moves;                               // +0x40, the movement that it listens to

 private:
    void listen_to(CEnemyMovement* moves);           // or to none. Inline at 0x00330D04, 0x003307B0
    void show_end() const;                           // the action for it, by which way it dives. @ 0x00330604
    void look_ahead() const;                         // from the side, as it does while it doesn't dive. @ 0x005930C8
    void stand_here() const;                         // its navigation is told so. Inline at 0x00330EB0, 0x003308F8
};

// vtable 0x006DCE58
class CCharClassGulluggAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1A8;
    static CClass s_class;   // @ 0x00786570
    static void declare(Declare<CCharClassGulluggAIComponent>&) {}
    const CClass* get_class() const override { return &s_class; }
    void set_defaults() override;                                              // @ 0x00412348
    void add_presets() override { ++m_presets; }     // a CEnemyPreset (0x00783DC8), which holds nothing but whose it is. @ 0x004125C0
    void add_attacks() override;                                               // @ 0x00412364
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C4E50

    CCharClassGulluggDiveAttack m_dive;              // +0x124
};

// vtable 0x006D3AF8
class CGulluggAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x924;
    static CClass s_class;   // @ 0x007865FC
    static void declare(Declare<CGulluggAIComponent>&) {}
    const CClass* get_class() const override { return &s_class; }
    bool goes_by_motion_speed() const override { return true; }                // @ 0x005B6B68
    void step(float delta) override;                                           // @ 0x003685A4
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x003685E8

    CGulluggDiveAttack m_dive;                       // +0x8D8
    // +0x91C not kept, 4 bytes: its settings once more
    bool m_is_on_path = false;                       // +0x920, it goes to a place of one
};

}  // namespace msr::game
