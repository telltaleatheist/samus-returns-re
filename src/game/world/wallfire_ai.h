// The wallfires, machines in the walls that breathe fire while Samus is before them. docs/attacks.md, "The wallfire's flame".
#pragma once
#include <cstdint>
#include <memory>

#include "game/world/ai_attack_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/robot_ai.h"

namespace msr::game {

class Collider;

// The one preset of their attacks: at any distance, and with no pause of its own. In 0x00442360, 0x0041EC40
std::unique_ptr<CAttackPreset> whenever();

// One whose pause its behavior tree sets. vtable 0x006CC700
class CTimedAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0077C52C
    static void declare(Declare<CTimedAttack>&) {}                   // @ 0x00274C30
    const CClass* get_class() const override { return &s_class; }
    float pause_after(CEntity&, int32_t) const override { return m_pause; }   // @ 0x005A4AB8

    float m_pause = 0;                               // +0x10, seconds
};

// vtable 0x006DDBD4
class CCharClassWallfireFlameAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x110;
    static CClass s_class;   // @ 0x0078BE2C
    static void declare(Declare<CCharClassWallfireFlameAttack>&) {}  // @ 0x0041F2D4
    const CClass* get_class() const override { return &s_class; }

    float m_prepares_for = 0.5f;                     // +0x84, seconds; what the file has for it goes nowhere
    float m_lasts = 3.0f;                            // +0x88
    // +0x8C not kept, 4 bytes: the file's seconds between two, which nothing found reads
    float m_burns_after = 0;                         // +0x90, seconds of the flame until it hurts
    // +0x94 not kept, 124 bytes: a hit of 100 that nothing found gives
};

// It opens, smokes, and breathes fire. vtable 0x006D5618
class CWallfireFlameAttack : public CTimedAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0078BF44
    static void declare(Declare<CWallfireFlameAttack>&) {}           // @ 0x0038BE2C
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x0038C0CC
    void begins() override;                                          // @ 0x0038C00C
    void step(float delta) override;                                 // @ 0x0038BEA0
    void ends() override { burn(false); }                            // @ 0x0038BE80
    void event_142() override;                                       // the fire comes. @ 0x0038BE30

    enum class Phase : int32_t { kOpens = 0, kPrepares = 1, kBurns = 2, kCloses = 3 };

    const CCharClassWallfireFlameAttack* m_its_flame = nullptr;      // +0x14
    float m_prepares_for = 0;                        // +0x18, seconds left
    float m_lasts = 0;                               // +0x1C
    Phase m_phase = Phase::kOpens;                   // +0x20
    float m_burns_after = -1.0f;                     // +0x24, seconds left; below 0: it burns, or won't
    StringId m_flame{""};                            // +0x28, the action, by how much room it has
    Collider* m_fire = nullptr;                      // +0x2C

 private:
    void burn(bool on);                              // whoever is in the fire is hurt
};

// vtable 0x006DFB98
class CCharClassWallfireFlameAIComponent : public CCharClassRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x24C;
    static CClass s_class;   // @ 0x0078C05C
    static void declare(Declare<CCharClassWallfireFlameAIComponent>& d);   // @ 0x004426D0
    const CClass* get_class() const override { return &s_class; }
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x004425B8
    void add_attacks() override;                                     // @ 0x00442360
    ElectrifiedReaction reaction_to_armor(const Hit& hit) const override;   // not of its fire. @ 0x005CAC70, 0x005CAC6C

    float m_between = 3.0f;                          // +0x128, seconds; its behavior tree has its own
    float m_prepares_for = 0.5f;                     // +0x12C, which nothing found reads
    float m_lasts = 3.0f;                            // +0x130
    float m_burns_after = 0.5f;                      // +0x134
    float m_short = 450.0f;                          // +0x138, with a wall nearer than this its flame is a short one
    CCharClassWallfireFlameAttack m_flame;           // +0x13C
};

// vtable 0x006DAE2C
class CWallfireFlameAIComponent : public CRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x914;
    static CClass s_class;   // @ 0x0078C174
    static void declare(Declare<CWallfireFlameAIComponent>&) {}      // @ 0x003E4B90
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003E4DF0
    void begin_play() override;                                      // whether there is room before it, and its fires are out. @ 0x003E4C0C
    void bumped(CEntity& who, const Hit& hit) override;              // not by its long flame. @ 0x003E4B94

    // +0x8DC not kept, 4 bytes: its settings once more
    bool m_is_short = false;                         // +0x8E0
    CWallfireFlameAttack m_flame;                    // +0x8E4
};

// The black ones, which have a shield (enemy_shield_component.h) in place of the armor. vtable 0x006E0248
class CCharClassWallfireFlameBlackAIComponent : public CCharClassWallfireFlameAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x24C;
    static CClass s_class;   // @ 0x0078BBFC
    static void declare(Declare<CCharClassWallfireFlameBlackAIComponent>&) {}   // @ 0x00449760
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DE568
class CWallfireFlameBlackAIComponent : public CWallfireFlameAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x918;
    static CClass s_class;   // @ 0x0078BD14
    static void declare(Declare<CWallfireFlameBlackAIComponent>&) {} // @ 0x0042D3B8
    const CClass* get_class() const override { return &s_class; }
    HitResult met_hit(Hit& hit) override;                            // it only wakes. @ 0x0042D3BC
};

// vtable 0x006DE134
class CWallfireFlameAttackComponent : public CAIAttackComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1FC;
    static CClass s_class;   // @ 0x0078C200
    static void declare(Declare<CWallfireFlameAttackComponent>&) {}  // @ 0x004220F8
    const CClass* get_class() const override { return &s_class; }
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // its fire hurts in the Screw Attack too. @ 0x004220FC
};

}  // namespace msr::game
