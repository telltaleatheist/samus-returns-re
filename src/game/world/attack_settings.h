// The settings of one attack of a creature with an AI: when it may begin, by how far off the target is and more, and its presets. docs/attacks.md.
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/reflection/class.h"
#include "game/world/attack.h"

namespace msr::game {

class CCharClassAttack;
class CEntity;
struct AttackAsked;

// vtable 0x006CCA48
class CAttackPreset : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0077C414
    static void declare(Declare<CAttackPreset>& d);                  // @ 0x002A478C
    const CClass* get_class() const override { return &s_class; }

    // Whether the attack may begin now, by this preset. vtable +0x14. @ 0x005A84FC
    virtual bool allows(const AttackAsked& asked, const CCharClassAttack& its) const;

    virtual float chance(const AttackAsked&) const { return 0; }     // how likely it is among several. vtable +0x18. @ 0x005A8520

    // +0x08 not kept, 4 bytes: a number that nothing ported reads
    bool m_enabled = true;                           // +0x0C
    const CCharClassAttack* m_of = nullptr;          // +0x10, whose list has it
};

// vtable 0x006D59E0
class CAttackPreset_Default : public CAttackPreset {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0077C4A0
    static void declare(Declare<CAttackPreset_Default>& d);          // @ 0x003900D4
    const CClass* get_class() const override { return &s_class; }

    // Left out: planes that the target must be past (+0x8C), and how much room must be behind the creature (+0x48). @ 0x005B9784
    bool allows(const AttackAsked& asked, const CCharClassAttack& its) const override;
    float chance(const AttackAsked& asked) const override;           // by how far its creature is from its target. @ 0x005BA428
    float pause() const;                                             // after the attack, in seconds. vtable +0x1C. @ 0x005BA3EC

    float m_least_pause = 0;                         // +0x18
    float m_most_pause = 0;                          // +0x1C
    float m_again_after = 0;                         // +0x20, seconds after the same attack's end
    float m_abuse_time = -1.0f;                      // +0x24
    float m_near = 0;                                // +0x28, how likely it is at a short distance
    float m_medium = 0;                              // +0x2C
    float m_far = 0;                                 // +0x30
    float m_abused_near = 0;                         // +0x34
    float m_abused_medium = 0;                       // +0x38
    float m_abused_far = 0;                          // +0x3C
    bool m_looks_to_target = true;                   // +0x40
    bool m_looks_away = false;                       // +0x41
    enum Player : uint32_t { kOnFloor = 1, kInAir = 2 };
    uint32_t m_player_is = 0;                        // +0x44, of Player: where she must be
    bool m_minds_distance = false;                   // +0x4C, the attack's distances count here too, with the height
    float m_at_end_for = -1.0f;                      // +0x50, seconds that a boss must have been at the end of its arena, with the target beyond it; below 0 for any
    float m_at_end_less_than = -1.0f;                // +0x54, and only for less than this
    List<String> m_past;                             // +0x58, points of the level as in the next: it must come to stand in front of the plane through each, which looks as the point does
    List<String> m_short_of;                         // +0x70, points of the level by the names that its AI knows: to attack it must come to stand short of one of them, as it looks. None: anywhere
};

// vtable 0x006CF294
class CCharClassAttack : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x0077BAC8
    static void declare(Declare<CCharClassAttack>&) {}               // @ 0x002EC3F8
    const CClass* get_class() const override { return &s_class; }

    virtual StringId action(const CEntity& /*own*/) const { return m_action; }   // vtable +0x14. @ 0x005AC02C
    // How near and how far off the target may be, from the outside of it; below 0 for any. vtable +0x18, +0x1C. @ 0x005AC044, 0x005AC03C
    virtual float least_distance(const CEntity&) const { return m_least_distance; }
    virtual float most_distance(const CEntity&) const { return m_most_distance; }

    CCharClassAttack() = default;                                    // @ 0x002EC3FC
    CCharClassAttack(const CCharClassAttack&) = delete;
    ~CCharClassAttack() override;                                    // @ 0x002EC514
    CAttackPreset& add_preset(std::unique_ptr<CAttackPreset> preset);   // inline at 0x00412364
    // Null past the last. FIX (A): below 0 too, where the original reads before the list. @ 0x005AC04C
    const CAttackPreset* preset(int32_t number) const;

    enum class Flying : uint8_t { kEither, kNot, kOnly };
    enum Target : uint32_t { kInAir = 0x02, kOnGround = 0x04, kNotCrouched = 0x08, kNotBall = 0x10, kNotHanging = 0x20 };

    List<CAttackPreset*> m_presets;                  // +0x08, its own
    StringId m_action{""};                           // +0x20
    StringId m_name{""};                             // +0x24
    Flying m_flying = Flying::kEither;               // +0x28, what the creature must be
    bool m_on_screen = true;                         // +0x29, only after it was on the screen for
    float m_on_screen_for = 0.4f;                    // +0x2C, so many seconds
    Sight m_sight = Sight::kNone;                    // +0x30, there four bytes: what must see the target
    SightLine m_line;                                // +0x34
    float m_after_begin = -1.0f;                     // +0x48, seconds of its life without an attack until this may be the first
    uint32_t m_target_is = 0;                        // +0x4C, of Target
    bool m_after_pause = true;                       // +0x50, not while it pauses after another
    bool m_reaches_target = false;                   // +0x51, only while it can get there
    float m_after_2C4 = -1.0f;                       // +0x54, seconds that the AI's m2C4 must have got to, unless the target is nearer than
    float m_near_enough = -1.0f;                     // +0x58, this
    float m_after_2C8 = -1.0f;                       // +0x5C, the same for m2C8
    float m_after_2CC = -1.0f;                       // +0x60, and for m2CC, at any distance
    float m_electrified_for = -1.0f;                 // +0x64, not with less left of being electrified
    float m_after_fight_began = -1.0f;               // +0x68, of a boss, seconds of its fight
    int32_t m_left_out = -1;                         // +0x6C, it comes first once it isn't among so many of the last ones; 0 or less: 4
    StringId m_alike{""};                            // +0x70, those with the same one count for it there
    float m_most_height = -1.0f;                     // +0x74, how far above it the target may be; below 0 for any
    float m_least_distance = -1.0f;                  // +0x78
    float m_most_distance = -1.0f;                   // +0x7C
    float m_after_hold = 0.0f;                       // +0x80, not sooner after the player let go of it, nor while she holds it
};

// It looks to its target, or away from it while it turns; what stands straight above or below counts either way. In 0x005B9784, 0x005BB040
bool looks_to(const CEntity& own, const CEntity& target);
// The way from one x to another is the way that it looks and is turned. In 0x002F4D60, 0x002F55A8, 0x005B9784
bool is_ahead(const CEntity& own, float from, float there);
bool is_turning(const CEntity& entity);              // an action plays that has turned it round if it is cut short. @ 0x00354068

}  // namespace msr::game
