// The Lightning Armor: while it is on, a hit costs Samus Aeion instead of energy. docs/abilities.md.
#pragma once
#include <limits>

#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/ability.h"
#include "game/world/entity.h"

namespace msr::game {

enum class ElectrifiedReaction : int32_t;

// Vtable 0x006D47E0, class record 0x0077A768. Left out: what it does to a swarm that touches her (its +0x8C).
class CAbilityEnergyShield : public CAbility {
 public:
    static constexpr uint32_t k3dsSize = 0x208;

    explicit CAbilityEnergyShield(const AbilityKind& kind) : CAbility(kind) {}   // @ 0x0037A9EC

    void step(float delta) override;                                  // @ 0x0037A24C
    Color color() const override;                                     // @ 0x005B75D4

    bool shields(const Hit& hit) const;                               // it is on, and that is nothing it lets through. @ 0x005B7588
    bool was_just_hit_by(const Hit& hit) const;                       // who hits did so a moment ago. @ 0x005B7620
    // What comes of a hit: kShielded, kCannotBeHurt when her blow struck who hits, else kNothing. What of it is left then hurts her. @ 0x0037A508
    HitResult keep_off(Hit& hit);
    // Her electric blow struck that one: it costs Aeion by what a touch of theirs does, and they can't hit her for a moment. @ 0x0037A398, with 0x003733F0
    void struck(CEntity& who);
    // It countered that one, by a touch or by that hit of theirs, which costs the same whatever suit she has. @ 0x00372264
    void countered(const CEntity& who, const Hit* hit);
    bool had_reaction() const;                                        // a hit a moment ago did more than cost Aeion. In 0x005A47DC

    static constexpr float kSameAgainAfter = 0.1f;   // +0x1DC, seconds: "m_fIgnoreLastBlockedImpactDamageForTime"
    static constexpr float kReactsAgainAfter = 0.7f;   // +0x1E0: "m_fIgnoreDamageWithReactionForTime"
    static constexpr float kFlashes = 1.5f;          // +0x1CC

    // +0x13C not kept, 20 bytes: the names of its parts, which nothing changes
    bool m_hit_without_reaction = false;             // +0x15E, of the last hit, which is kept whole there (+0x150, 124 bytes)
    float m_flash_left = 0;                          // +0x1D0
    int32_t m_flash_steps = 0;                       // +0x1D4
    float m_effect_left = 0;                         // +0x1D8
    EntityHandle m_hit_by;                           // +0x1E4, who hit last
    float m_hit_at = -std::numeric_limits<float>::max();         // +0x1E8, the game's time
    float m_reaction_at = -std::numeric_limits<float>::max();    // +0x1EC, when one last did more than cost Aeion
    bool m_is_seen = false;                          // +0x1F0, and heard
    sound::SoundId m_hum = 0;                        // +0x1F8
    sound::SoundId m_crackle = 0;                    // +0x200, of hits that go on

 protected:
    void begin_active() override;                                     // @ 0x0037271C
    void end_active() override;                                       // @ 0x003723E8
    void step_active(float delta) override;                           // @ 0x0037256C

 private:
    void show(bool on);                                               // on her and the ball. @ 0x00373228
    void show_hit(bool on);                                           // lightning about her. @ 0x0037A100
    void flash();                                                     // @ 0x00372934
    ElectrifiedReaction reaction_to(const Hit& hit) const;            // of who hits. @ 0x005B7688
    void stop_push(Hit& hit);                                         // @ 0x0037309C
    void stop_electrified(Hit& hit, bool with_action);                // @ 0x003734F8
    void burst(const Vector3& at, const Vector3& way);                // where it stopped something. @ 0x00372858
    void cost(Hit& hit) { cost(hit, price_of(hit)); }
    void cost(Hit& hit, float aeion);                                 // and what she can't pay for is left of the hit. @ 0x0037367C
    float price_of(const Hit& hit) const;                             // @ 0x005B77BC
    float price_of_blow(const StringId& damage) const;                // against one that does such; the same with its last argument
    void tell(const Hit& hit, bool kept_off, float hit_before);       // with the sound of one that goes on. @ 0x00372AD4
};

// Of who plays now; null: they have no such ability. @ 0x002711DC
CAbilityEnergyShield* lightning_armor_of_player();
// Whether that is the player, whose armor has what it lost to such a hit given back. @ 0x005A99A4, 0x0059F588, 0x005A4760
bool armor_gives_back(const CEntity& who, const Hit& hit);
bool armor_had_reaction();                           // that of the player. @ 0x005A47DC

}  // namespace msr::game
