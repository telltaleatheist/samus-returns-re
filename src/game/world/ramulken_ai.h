// The AI of a ramulken, a beast that goes along walls, and its attack: it rolls up and rushes along its path. docs/attacks.md, "The ramulken's rush".
#pragma once
#include <cstdint>
#include <optional>

#include "game/world/ai_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/moheek_ai.h"

namespace msr::game {

// Its settings, which its AI's fill (0x0041E89C). vtable 0x006DCFEC
class CCharClassRamulkenRushAttack : public CCharClassRamAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xC4;
    static CClass s_class;   // @ 0x0078A064
    static void declare(Declare<CCharClassRamulkenRushAttack>&) {}   // @ 0x004135F4
    const CClass* get_class() const override { return &s_class; }

    float m_goes = 500.0f;                           // +0xAC, how far along the path
    float m_goes_last = 500.0f;                      // +0xB0, the last of several; not set by itself
    float m_reached_behind = 1.5f;                   // +0xB4, seconds within reach after which a target behind it counts too
    int32_t m_rushes = 1;                            // +0xB8, how many in one attack, with a turn between two
    float m_least_before_turn = 100.0f;              // +0xBC, that it has gone
    float m_past_before_turn = 200.0f;               // +0xC0, how far it is past its target then
};

// vtable 0x006D41AC
class CRamulkenRushAttack : public CRamAttack,       // +0x00
                            public StepListener {       // +0x38, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static CClass s_class;   // @ 0x0078A0F0
    static void declare(Declare<CRamulkenRushAttack>&) {}            // @ 0x0036D174
    const CClass* get_class() const override { return &s_class; }

    CRamulkenRushAttack() = default;                                 // @ 0x0036DE34
    CRamulkenRushAttack(const CRamulkenRushAttack&) = delete;
    ~CRamulkenRushAttack() override { listen_to(nullptr); }          // @ 0x0036DF38, 0x0036DE9C

    void take_settings(const CCharClassAttack* its) override;        // @ 0x0036DDFC
    void begins() override;                                          // @ 0x0036DAA8
    void step(float delta) override;                                 // @ 0x0036D7D0
    void ends() override;                                            // @ 0x0036D718
    // A target behind it counts too, once it was within reach for long enough. @ 0x005B6E2C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    float carries() const override;                                  // as far as its settings say. @ 0x005B7054
    void stepped(How how) override;                                  // it is over where something stops it, or goes the other way. @ 0x0036D0F8
    void met_bomb();                                                 // a bomb ends it. @ 0x0036DD5C

    const CCharClassRamulkenRushAttack* m_its_rush = nullptr;        // +0x14
    Vector3 m_at{0, 0, 0};                           // +0x18, on the path, in the last step
    float m_gone = 0;                                // +0x24
    Vector3 m_to{0, 0, 0};                           // +0x28, where it is to end
    bool m_is_ending = false;                        // +0x34
    ObjectRef m_told_by;                             // +0x44, the movement that it listens to
    ObjectRef m_moves;                               // +0x48, that of its creature, also when the attack is over
    int32_t m_left = 0;                              // +0x4C, rushes, this one among them; not set by itself

 private:
    CEnemyMovement* movement() const { return static_cast<CEnemyMovement*>(m_moves.get()); }
    void listen_to(CEnemyMovement* moves);           // or to none
    void end();                                      // the action for it, once
    void begin_rush();                               // @ 0x0036CEB0
    void turn_back();                                // and rush again. @ 0x0036D178
    std::optional<float> past_target() const;        // how far, by left and right alone; none without a movement or a target. In 0x0036D038, 0x0036D7D0
    bool may_turn_back() const;                      // @ 0x0036D038
    bool is_there() const;                           // it has gone as far as it goes, or is near its end
};

// vtable 0x006DDAC4
class CCharClassRamulkenAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x208;
    static CClass s_class;   // @ 0x0078A17C
    static void declare(Declare<CCharClassRamulkenAIComponent>& d);  // @ 0x0041E5BC
    const CClass* get_class() const override { return &s_class; }
    CCharClassRamulkenAIComponent() { m_follows = Follows::kWalls; }   // @ 0x0041E524
    void set_defaults() override;                                    // @ 0x0041E460
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x0041E480
    void add_attacks() override;                                     // @ 0x0041E89C
    Struck struck(const CEntity& own) const override { return struck_by_action(own); }   // @ 0x005C5D58

    float m_goes = 500.0f;                           // +0x124, these for its attack
    float m_goes_last = 500.0f;                      // +0x128
    float m_after_thrown = 8.0f;                     // +0x12C, seconds after a blow threw it back, unless its target is nearer than the next
    float m_near_after_thrown = -1.0f;               // +0x130
    float m_reached_behind = 1.5f;                   // +0x134
    int32_t m_rushes = 1;                            // +0x138
    float m_least_before_turn = 100.0f;              // +0x13C
    float m_past_before_turn = 200.0f;               // +0x140
    CCharClassRamulkenRushAttack m_rush;             // +0x144
};

// vtable 0x006D50F0
class CRamulkenAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x92C;
    static CClass s_class;   // @ 0x0078A208
    static void declare(Declare<CRamulkenAIComponent>&) {}           // @ 0x0038635C
    const CClass* get_class() const override { return &s_class; }
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003864B0
    // Its shell keeps off all but what is strong, and a bomb stops its rush. @ 0x00386364
    HitResult met_hit(Hit& hit) override;
    void thrown_back(CEntity& by, uint32_t blow) override;           // it is told to go on to the player's side. @ 0x00386114

    // +0x8D8 not kept, 4 bytes: its settings once more
    CRamulkenRushAttack m_rush;                      // +0x8DC
};

}  // namespace msr::game
