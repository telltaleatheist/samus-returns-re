// Ridley's grab: he flies at Samus with his claws open, carries her to the end of his room and beats her against it. docs/ridley.md, "His grab".
#pragma once
#include <cstdint>

#include "game/world/ridley_attacks.h"

namespace msr::game {

// vtable 0x006DB3A4
class CCharClassRidleyGrabAttack : public CCharClassRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078A4C4
    static void declare(Declare<CCharClassRidleyGrabAttack>&) {}     // @ 0x003F2AD0
    const CClass* get_class() const override { return &s_class; }

    CCharClassRidleyGrabAttack() { m_hears_actions = true; }         // @ 0x003F2AD4

    float m_stops_from_wall = 630.0f;                // +0x90, from the end of his room
    float m_goes_past = 400.0f;                      // +0x94, so far past his target he turns
    float m_turns_past = 100.0f;                     // +0x98, the same as he is about to set off
};

// vtable 0x006D0B80
class CRidleyGrabAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0078ABE0
    static void declare(Declare<CRidleyGrabAttack>&) {}              // @ 0x00320168
    const CClass* get_class() const override { return &s_class; }

    CRidleyGrabAttack() = default;                                   // @ 0x003208D8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x003208A0
    void begins() override;                                          // he comes down to the height that he flies at. @ 0x003207EC
    void step(float delta) override;                                 // @ 0x00320374
    bool action_ended(const Action& ended) override;                 // he sets off, or he is back from the wall. @ 0x0032016C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // not for a Space Jump, nor for a ball that a floor holds. @ 0x005AF008
    void distances(int32_t preset, float* least, float* most) const override;      // so far off for one ahead of him that is nearer; else what they were. @ 0x005AF120

    void touched_her() { if (!m_has_her) m_takes_hold = true; }      // in the next step, not amid the collisions. @ 0x003200F8

    const CCharClassRidleyGrabAttack* m_its_grab = nullptr;   // +0x24, its settings, if they are such
    bool m_is_on_its_way = false;                    // +0x28
    bool m_is_past = false;                          // +0x29, or at the wall: he flies on no more
    bool m_has_her = false;                          // +0x2A
    bool m_beats_her = false;                        // +0x2B, the last action has begun
    bool m_takes_hold = false;                       // +0x2C

 private:
    float ahead(const CEntity& target) const;        // of him, the way that he looks; below 0 behind him. In 0x0032016C and 0x00320374
    void take_hold();
    void carry_her();
    void fly();
};

}  // namespace msr::game
