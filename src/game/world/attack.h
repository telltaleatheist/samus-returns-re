// One of the attacks that a creature with an AI chooses among. The base does nothing: each creature's own say what happens. docs/attacks.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"

namespace msr::game {

class CAttack;
class CAttackPreset;
class CCharClassAttack;
class CEntity;
struct Hit;
struct Touch;

// What must not stand between a creature and its target: on the line, on two from its front and its back, or on a curve of several lines.
enum class Sight : uint8_t { kNone = 0, kPosition = 1, kFrontAndBack = 2, kParabolic = 3 };

// Where that line begins and ends, when that isn't the places of the two.
struct SightLine {
    static constexpr uint32_t k3dsSize = 0x14;
    int32_t m_pieces = 3;                            // +0x00, of a curve
    Vector2 m_from{0, 0};                            // +0x04, ahead of the creature and above it
    Vector2 m_to{0, 0};                              // +0x0C, beside its target and above that
};

// One that is over.
struct AttackDone {
    static constexpr uint32_t k3dsSize = 0x18;
    // +0x00 not kept, 4 bytes: its vtable
    const CAttack* m_attack = nullptr;               // +0x04
    float m_at = 0;                                  // +0x08, the game's time at its end
    // +0x0C not kept, 12 bytes: whether it hurt someone, which nothing ported reads; and the one before and after
};

// What an attack is asked with, whether it may be chosen; and which may be.
struct AttackAsked {                                 // @ 0x002E3E90
    static constexpr uint32_t k3dsSize = 0x30;
    const CEntity* m_own = nullptr;                  // +0x00
    float m_far = -1.0f;                             // +0x04, how far off the target is, for the attack's most; below 0 when that doesn't count
    float m_near = -1.0f;                            // +0x08, for its least
    const CClass* m_class = nullptr;                 // +0x0C, only an attack of this one, if there is one
    bool m_abused = false;                           // +0x10, that a preset is as likely as its m_abused_near and the next two say
    bool m_minds_look = true;                        // +0x11
    bool m_disabled_too = false;                     // +0x12
    const List<AttackDone>* m_done = nullptr;        // +0x14, there the last first, here the last at the end
    List<CAttack*> m_may{};                          // +0x18, a list with a fixed room in the original
};

// vtable 0x006E0704
class CAttack : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x10;
    static CClass s_class;   // @ 0x0077B898
    static void declare(Declare<CAttack>&) {}                        // @ 0x00592638
    const CClass* get_class() const override { return &s_class; }

    virtual void take_settings(const CCharClassAttack* its) { m_its = its; }   // vtable +0x14. @ 0x0059265C
    virtual void begins() {}                                         // vtable +0x18
    virtual void step(float /*delta*/) {}                            // vtable +0x1C
    virtual void ends() {}                                           // vtable +0x20
    // Whether it may begin now, with its AI's preset of that number. vtable +0x24. Left out: what CCharClassAttack leaves out; that
    // "Ignore Attack" may say to count no longer once the action is over (in 0x005E2D70); that creatures take turns (0x0015D4F0); and one that
    // looks for a ball (Target::kNotBall). @ 0x005E19D4
    virtual bool may_be_chosen(const AttackAsked& asked, int32_t preset) const;
    virtual void event_148() {}                                      // vtable +0x28, its action set that off
    virtual void event_142() {}                                      // vtable +0x2C
    virtual void has_hurt(CEntity& /*own*/, CEntity& /*who*/, Hit&) {}   // vtable +0x30
    virtual void met(CEntity& /*own*/, const Touch&) {}              // vtable +0x34, its movement was stopped
    virtual float pause_after(CEntity& own, int32_t preset) const;   // the seconds until the next, after one with that preset. vtable +0x38. @ 0x005E28E8
    virtual StringId action(CEntity& own) const;                     // that it plays. vtable +0x3C. @ 0x005E26D4

    // The least and the most distance from the middle of its target, with that preset; -1 for any. vtable +0x40. @ 0x005E270C
    virtual void distances(int32_t preset, float* least, float* most) const;

    // Its settings' preset of that number, or, when this is the attack that its AI is forced to, of the forced number. @ 0x005E2E84
    const CAttackPreset* preset(int32_t number) const;
    const StringId& name() const;                                    // @ 0x005E2E6C

    // The target, so far off for the least and for the most, isn't too near or too far. One that is chosen already and that something stopped may begin at any distance but too near.
    bool is_in_reach(const AttackAsked& asked, float near, float far) const;
    // The place that far along its creature's path, the way that it goes, or for a length below 0 the other way. False, and nothing written, where the path ends sooner:
    // the original writes a place past the end then, which nothing found reads. @ 0x005E293C
    bool place_on_path(float length, Vector3* there) const;

    CEntity* m_entity = nullptr;                     // +0x08, whose it is
    const CCharClassAttack* m_its = nullptr;         // +0x0C, its settings

 private:
    bool ai_lets(const AttackAsked& asked) const;
    float from_middle(float distance) const;                         // of its target, one from the outside of it; -1 for any
    bool path_is_right(const AttackAsked& asked) const;
    bool was_stopped(const AttackAsked& asked) const;                // it is chosen already, and something stopped the creature
    bool target_is_right() const;
};

}  // namespace msr::game
