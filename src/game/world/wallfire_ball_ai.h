// The wallfires that spit balls of fire, by their times, whether Samus is there or not. docs/attacks.md, "The wallfire's ball of fire".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/world/wallfire_ai.h"

namespace msr::game {

// vtable 0x006DF244
class CCharClassWallfireFireBallAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static CClass s_class;   // @ 0x0078BDA0
    static void declare(Declare<CCharClassWallfireFireBallAttack>&) {}   // @ 0x00433324
    const CClass* get_class() const override { return &s_class; }

    float m_prepares_for = 0.5f;                     // +0x84, seconds
    // +0x88 not kept, 8 bytes: the seconds between two and how far a ball goes, 1000, which nothing found reads
    float m_speed = 100.0f;                          // +0x90, of the ball, in a second
    String m_damage;                                 // +0x94, a tunable number's name
};

// It opens, and once it has smoked its action has it spit. vtable 0x006D8C88
class CWallfireFireBallAttack : public CTimedAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x0078BEB8
    static void declare(Declare<CWallfireFireBallAttack>&) {}        // @ 0x003BD654
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003BDA2C
    void begins() override;                                          // @ 0x003BDA10
    void step(float delta) override;                                 // @ 0x003BD9BC
    void event_142() override;                                       // the ball flies, out of its mouth. @ 0x003BD658

    const CCharClassWallfireFireBallAttack* m_its_ball = nullptr;    // +0x14
    float m_prepares_for = 0;                        // +0x18, seconds left
};

// vtable 0x006DDB74
class CCharClassWallfireAIComponent : public CCharClassRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1F4;
    static CClass s_class;   // @ 0x0078BFD0
    static void declare(Declare<CCharClassWallfireAIComponent>& d);  // @ 0x0041EFD0
    const CClass* get_class() const override { return &s_class; }
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x0041EEB0
    void add_attacks() override;                                     // @ 0x0041EC40

    float m_between = 3.0f;                          // +0x128, seconds, until its behavior tree says otherwise
    float m_prepares_for = 0.5f;                     // +0x12C
    float m_farthest = 100.0f;                       // +0x130, which never gets to the attack; the file's usual one is 1000
    float m_speed = 100.0f;                          // +0x134; nothing found sets it before the file does
    CCharClassWallfireFireBallAttack m_ball;         // +0x138
    String m_damage;                                 // +0x1E0
};

// vtable 0x006D54A0
class CWallfireAIComponent : public CRobotAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8FC;
    static CClass s_class;   // @ 0x0078C0E8
    static void declare(Declare<CWallfireAIComponent>&) {}           // @ 0x0038BCF4
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0038BCFC

    // +0x8DC not kept, 4 bytes: its settings once more
    CWallfireFireBallAttack m_ball;                  // +0x8E0
};

// The black ones of later areas, which have a shield in place of the armor. vtable 0x006DFB38
class CCharClassWallfireBlackAIComponent : public CCharClassWallfireAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1F4;
    static CClass s_class;   // @ 0x0078BB70
    static void declare(Declare<CCharClassWallfireBlackAIComponent>&) {}   // @ 0x00442348
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DACB4
class CWallfireBlackAIComponent : public CWallfireAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x900;
    static CClass s_class;   // @ 0x0078BC88
    static void declare(Declare<CWallfireBlackAIComponent>&) {}      // @ 0x003E4B08
    const CClass* get_class() const override { return &s_class; }
    HitResult met_hit(Hit& hit) override;                            // it only wakes. @ 0x003E4B0C
};

}  // namespace msr::game
