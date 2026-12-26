// The AI of a hornoad, and its one attack: it jumps at Samus. docs/attacks.md, "The hornoad's jump".
#pragma once
#include <cstdint>

#include "game/world/ai_component.h"
#include "game/world/finish_in_limits_attack.h"

namespace msr::game {

// vtable 0x006DF134
class CCharClassHornoadRabidJumpAttack : public CCharClassFinishInLimitsAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x00786C08
    static void declare(Declare<CCharClassHornoadRabidJumpAttack>&) {}         // @ 0x00432E8C
    const CClass* get_class() const override { return &s_class; }
    // One of three, by how near the Morph Ball is, or, while Samus stands there, by how far its path goes on. @ 0x005C8D7C
    StringId action(const CEntity& own) const override;
};

// vtable 0x006D8414
class CHornoadRabidJumpAttack : public CFinishInLimitsAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00786D20
    static void declare(Declare<CHornoadRabidJumpAttack>&) {}                  // @ 0x003B7644
    const CClass* get_class() const override { return &s_class; }

    // +0x14 not kept, 4 bytes: its settings once more, which nothing found reads. @ 0x003B7648
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // only while it looks straight left or right. @ 0x005BCED8
    float carries() const override;                                            // @ 0x005BCF8C
};

// vtable 0x006DCEB8
class CCharClassHornoadAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1BC;
    static CClass s_class;   // @ 0x00786E38
    static void declare(Declare<CCharClassHornoadAIComponent>& d);             // @ 0x00412A64
    const CClass* get_class() const override { return &s_class; }
    CCharClassHornoadAIComponent() { m_follows = Follows::kGround; }           // @ 0x00412B48
    void set_defaults() override;                                              // @ 0x004126EC
    void add_presets() override { ++m_presets; }     // a CEnemyPreset (0x00783DC8), which holds nothing but whose it is. @ 0x00412960
    void add_attacks() override;                                               // @ 0x0041270C
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C4EB0

    // How far each of its jumps carries it.
    float m_short_jump = 255.0f;                     // +0x124
    float m_medium_jump = 356.0f;                    // +0x128
    float m_long_jump = 509.0f;                      // +0x12C
    CCharClassHornoadRabidJumpAttack m_jump;         // +0x130
};

// vtable 0x006D3C6C
class CHornoadAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8F4;
    static CClass s_class;   // @ 0x00786F50
    static void declare(Declare<CHornoadAIComponent>&) {}                      // @ 0x003686D4
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;  // @ 0x00368978
    // With a single attack that may begin nothing is drawn or changed. Left out: with more, which only the stronger hornoads have (with 0x005A1DA8). @ 0x003686D8
    void order_attacks(AttackAsked&, int32_t /*preset*/, bool /*by_distance*/) const override {}

    // +0x8D8 not kept, 4 bytes: its settings once more
    CHornoadRabidJumpAttack m_jump;                  // +0x8DC
};

}  // namespace msr::game
