// In which order the Metroid Queen attacks. Her script has a list of combos for each of her three stages. A combo is a tree: after each attack one of those under it comes, by chance, until there is none.
// docs/queen.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/list.h"
#include "game/base/string_id.h"
#include "game/reflection/class.h"
#include "game/world/attack.h"

namespace msr::game {

class CQueenCombo;

// One attack of a combo.
// vtable 0x006D0AD8
class CQueenComboAttack : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0xF4;
    static CClass s_class;   // @ 0x00789EC0
    static void declare(Declare<CQueenComboAttack>& d);              // @ 0x0031F3C4
    const CClass* get_class() const override { return &s_class; }

    const StringId& forbidden() const { return m_forbidden_text; }   // @ 0x005E5888
    void forbid(const char* names);                                  // adds those between commas. @ 0x0031F5E0
    bool forbids(const StringId& combo) const;                       // that it comes next, when this was the last attack. @ 0x005AEF58

    CAttack* m_attack = nullptr;                     // +0x08, of the Queen; null for a name that she has none of
    float m_chance = 1.0f;                           // +0x0C, beside the others under the same one
    float m_seconds = 0;                             // +0x10, that she waits for in one that does nothing, that she roars for, or that an arc is there
    float m_least_pause = 0;                         // +0x14, after it, in seconds; below 0: none
    float m_most_pause = 0;                          // +0x18
    bool m_abort_when_hit = false;                   // +0x1C, once Samus was hit the combo is over
    bool m_needs_power_bomb = false;                 // +0x1D
    CQueenComboAttack* m_after = nullptr;            // +0x20
    CQueenCombo* m_combo = nullptr;                  // +0x24
    std::vector<CQueenComboAttack*> m_next;          // +0x28, there with room for 16
    std::vector<StringId> m_forbidden;               // +0x6C, there with room for 32
    StringId m_forbidden_text{""};                   // +0xF0
};

// vtable 0x006CBF7C
class CQueenCombo : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x00789E34
    static void declare(Declare<CQueenCombo>& d);                    // @ 0x002547E0
    const CClass* get_class() const override { return &s_class; }

    const StringId& forbidden() const { return m_forbidden_text; }   // @ 0x005E3E08
    void forbid(const char* names);                                  // @ 0x002548F0
    bool forbids(const StringId& combo) const;                       // right after this one. @ 0x0059FFF8

    StringId m_name{""};                             // +0x08
    CQueenComboAttack* m_first = nullptr;            // +0x0C
    float m_chance = 1.0f;                           // +0x10
    bool m_needs_power_bomb = false;                 // +0x14
    bool m_can_repeat = false;                       // +0x15
    std::vector<StringId> m_forbidden;               // +0x18, there with room for 32
    StringId m_forbidden_text{""};                   // +0x9C
};

// Ours alone as a struct of its own: in the original all of this is the AI's.
struct QueenCombos {
    static constexpr int32_t kStages = 3;

    // Null when that stage has one of the name already. FIX (A), here and in the next: null for another stage, where the original writes past its lists. In 0x0031965C
    CQueenCombo* create(int32_t stage, const char* name);
    // The first of the combo, or one that may follow `after`. In 0x00319E48
    CQueenComboAttack* add(int32_t stage, const char* combo, CAttack* attack, CQueenComboAttack* after);
    void clear();                                    // in 0x0031AB9C
    void begin_anew();                               // the combos stay. In 0x0031A994

    // Leaves of those that may come only the next one, or none. The combo that is at play goes on, or another one is drawn. `done`: the last at the end. `nothing`: her attack that does nothing. @ 0x0031BE2C
    void choose(List<CAttack*>& may, int32_t stage, const List<AttackDone>& done, int32_t power_bombs, const CAttack& nothing);
    float pause() const;                             // after the attack at play. In 0x003197DC
    void attack_ended();                             // the same
    void let_go(bool given_up);                      // the attack that was chosen, or it is over. In 0x0031AB24
    void end(bool forgets_last);                     // the one at play. In 0x0031E0C8, 0x0031B3C8, and 0x0031B904, which forgets the last attack too
    void samus_was_hit();                            // in 0x0031A56C and 0x0031D518
    bool step(float delta, bool attacks);            // whether the combo is over, as Samus was hit. In 0x0031DF5C

    int32_t number() const { return m_combo ? m_count : -1; }   // of the one at play. In 0x003C9E78 and others

    std::array<std::vector<std::unique_ptr<CQueenCombo>>, kStages> m_of_stage;   // +0x1518, there with room for 32 each
    std::vector<std::unique_ptr<CQueenComboAttack>> m_attacks;   // ours alone: whose they are
    CQueenCombo* m_combo = nullptr;                  // +0x16A8, at play
    CQueenComboAttack* m_attack = nullptr;           // +0x16AC, the same
    int32_t m_count = 0;                             // +0x16B0, how many combos began
    CQueenComboAttack* m_last = nullptr;             // +0x16B4
    bool m_aborts = false;                           // +0x16C0, once the attack at play is over
    bool m_samus_was_hit = false;                    // +0x16C1
    float m_since_hit = 0;                           // +0x16C4, seconds
    StringId m_wanted{""};                           // +0x1778, the name of the combo that is to come next, if it may

 private:
    void over(CQueenComboAttack* last);              // no combo is at play
    void draw_combo(const List<CAttack*>& may, int32_t stage, const List<AttackDone>& done, int32_t power_bombs);
    void draw_next(const List<CAttack*>& may, int32_t power_bombs);
};

}  // namespace msr::game
