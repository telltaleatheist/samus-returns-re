// The attack part of a creature with an AI: which of its attacks it is at, and what it plays once it runs into something. docs/attacks.md.
#pragma once
#include <cstdint>

#include "game/world/attack.h"
#include "game/world/attack_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/scenario.h"

namespace msr::game {

// vtable 0x006D110C
class CAIAttackComponent : public CAttackComponent,  // +0x00
                           public StepListener {     // +0x1DC, there three words: itself and its function
 public:
    static constexpr uint32_t k3dsSize = 0x1EC;
    static CClass s_class;   // @ 0x0079A930
    static void declare(Declare<CAIAttackComponent>& d);             // @ 0x003255C8
    const CClass* get_class() const override { return &s_class; }

    CAIAttackComponent() = default;                                  // @ 0x003267E4
    ~CAIAttackComponent() override { listen_to(nullptr); }
    void prepare() override;                                         // it hears how each step of its movement went. @ 0x003253D0
    void stepped(How how) override;                                  // a charge ends when it is stopped. Left out: a triple charge (0x003714E4). @ 0x00325560
    void put_away() override { ends(); }                             // @ 0x0032553C
    void step(float delta) override;                                 // @ 0x00326470
    int32_t call(FunctionCall& given) override;                      // @ 0x003266E8
    void happened(int16_t kind);                                     // in an action: 142 or 148. vtable +0x74. @ 0x00325C88

    void end_attack() override;                                      // @ 0x00326660
    HitResult hurt(CEntity& who, Hit& hit, Collider* theirs) override;   // @ 0x00326564
    HitResult touched(CEntity& who, const Touch& touch, Collider* theirs, bool whatever) override;   // @ 0x003265F4
    // Its action says what it plays then: one for when the player may take hold of it, and that is `kind`, another for when she may not. It is put level with her, or at least upright.
    // Left out: how often that was (+0x18C), which nothing found reads. @ 0x00325634
    void countered(CEntity& by, const Grab* kind) override;
    void begins() override;                                          // @ 0x00325378
    void ends() override;                                            // @ 0x00325340

    // Begins that attack with an action, its own for an empty name. When that has none either nothing begins, but the answer is yes. @ 0x00325124
    bool begin(float seconds, CAttack* attack, uint32_t flags, const StringId& action, int32_t frame);
    bool may_begin(CAttack& attack, uint32_t flags) const;           // @ 0x003252CC

    // Its movement met something: of any kind, and what stops it from the side.
    void met(const Touch& touch);                                    // @ 0x00325CE4
    void met_wall(const Touch& touch);                               // @ 0x003252B0

    String m_fail_action;                            // +0xA0, what a script gave: the action when it is countered
    String m_fail_action_no_grab;                    // +0xB4
    float mC4 = 0;                                   // +0xC4
    float m_fail_seconds = 0;                        // +0xC8
    float m_fail_shield_energy = 0;                  // +0xCC
    CAttack* m_attack = nullptr;                     // +0xD0, its AI's
    bool m_attack_hurt = false;                      // +0xD4, someone
    float mD8 = -1.0f;                               // +0xD8, seconds left, none at first, as the next
    float mDC = -1.0f;                               // +0xDC
    const ActionCall::Span* m_bump = nullptr;        // +0xE0, the tag "Damage On Bump" of the action at play
    // +0xE4 not kept, 164 bytes: what that says, and what goes with someone who bumped into it (docs/attacks.md)
    bool m_met = false;                              // +0x189, within a step
    bool m_met_wall = false;                         // +0x18A
    // +0x18B not kept, 1 byte: that its AI was stopped; nothing found sets it
    // +0x18C not kept, 4 bytes: how often it was countered
    LevelPath m_way;                                 // +0x190, that an attack goes along: its own, not one of the level's
    bool m_touched = false;                          // +0x1C0
    uint32_t m_countered_by = 0;                     // +0x1C4, which blow countered it, as CAbilityComponent::m_blow
    String m_bumped{""};                             // +0x1C8, what its action ended with: NONE or WALL, and empty before the first
    ObjectRef m_moves;                               // +0x1E8, the movement that it listens to

 private:
    void listen_to(CEnemyMovement* moves);           // or to none
    bool is_held() const;                            // it is off the ground, and may only go along it
    void look_for_bump();                            // @ 0x00325DD8
};

}  // namespace msr::game
