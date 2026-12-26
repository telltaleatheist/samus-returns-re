#include "game/world/attack.h"

#include "crt/arm_float.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/attack_settings.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

const CAIComponent* ai_of(const CEntity& entity) { return dynamic_cast<const CAIComponent*>(entity.way(Way::kAI)); }

// So many seconds must have gone since something, if it has begun.
bool is_long_enough(float since, float wanted) { return !(0 < wanted) || since <= 0 || since >= wanted; }

}  // namespace

const CAttackPreset* CAttack::preset(int32_t number) const {
    if (!m_its) return nullptr;
    const CAIComponent* const ai = m_entity ? ai_of(*m_entity) : nullptr;
    const bool forced = ai && !ai->m_forced_attack.empty() && ai->m_forced_attack == m_its->m_name;
    return m_its->preset(forced ? ai->m_forced_preset : number);
}

const StringId& CAttack::name() const {
    static const StringId kNone("");
    return m_its ? m_its->m_name : kNone;
}

float CAttack::pause_after(CEntity&, int32_t number) const {
    const auto* const its = dynamic_cast<const CAttackPreset_Default*>(preset(number));
    return its ? its->pause() : 0.0f;
}

StringId CAttack::action(CEntity&) const { return m_its ? m_its->action() : StringId(""); }

bool CAttack::ai_lets(const AttackAsked& asked) const {
    const CAIComponent& ai = *ai_of(*asked.m_own);
    if (!ai.m_forced_attack.empty() && !(ai.m_forced_attack == m_its->m_name)) return false;
    if (!ai.m1A0 || action_has(*asked.m_own, "Ignore Attack") || ai.m_no_attacks || ai.m8C4 > 0 || ai.m8C8) return false;
    if ((m_its->m_reaches_target && !ai.m_reached) || (m_its->m_after_pause && !(ai.m1A4 <= 0))) return false;

    const CEntity* const target = target_of(*asked.m_own);
    const float outside = canonical(m_entity->mC0 + (target ? target->mC0 : 0.0f));
    const bool near = 0 < m_its->m_near_enough && asked.m_near < canonical(outside + m_its->m_near_enough);
    if (!near && !(is_long_enough(ai.m2C4, m_its->m_after_2C4) && is_long_enough(ai.m2C8, m_its->m_after_2C8))) return false;
    if (!is_long_enough(ai.m2CC, m_its->m_after_2CC) || !is_long_enough(ai.m_electrified_for, m_its->m_electrified_for)) return false;
    if (0 < m_its->m_after_begin && ai.m_done.empty() && !(ai.m198 > m_its->m_after_begin)) return false;
    return !m_its->m_on_screen || ai.m_on_screen_for >= m_its->m_on_screen_for;
}

// From the middle of the target. One that is chosen already and that something stopped may begin at any distance but too near.
bool CAttack::distance_is_right(const AttackAsked& asked) const {
    const CEntity* const target = target_of(*asked.m_own);
    const float outside = target ? target->mC0 : 0.0f;
    float least = m_its->least_distance(*m_entity), most = m_its->most_distance(*m_entity);
    least = least >= 0 ? canonical(least + outside) : -1.0f;
    most = most >= 0 ? canonical(most + outside) : -1.0f;
    const bool near_enough = most < 0 || asked.m_far < 0 || asked.m_far <= most;
    if (least < 0) return near_enough;
    const bool far_enough = asked.m_near < 0 || least <= asked.m_near;
    if (far_enough && near_enough) return true;
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    const bool stopped = moves && moves->shows == 6 && ai_of(*asked.m_own)->m_chosen == this;
    return stopped && (most < 0 || far_enough);
}

bool CAttack::target_is_right() const {
    const CEntity* const target = target_of(*m_entity);
    const uint32_t wanted = m_its->m_target_is;
    if (!target || !wanted) return true;
    using C = CCharClassAttack;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement));
    if (moves && (((wanted & C::kInAir) && !moves->in_air) || ((wanted & C::kOnGround) && moves->in_air))) return false;
    if (!target->way(Way::kSamusMovement)) return true;
    return !((wanted & C::kNotHanging) && action_has(*target, "Hang")) && !((wanted & C::kNotCrouched) && action_has(*target, "Crouch"));
}

// FIX (A): one without settings, or of a creature without an AI, isn't chosen; the original reads through null.
bool CAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!m_its || !m_entity || !asked.m_own || !ai_of(*asked.m_own) || !ai_lets(asked)) return false;
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(asked.m_own->way(Way::kAIAttack));
    if (part && (part->mD8 > 0 || part->mDC > 0)) return false;
    if (asked.m_class && asked.m_class != get_class()) return false;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(asked.m_own->way(Way::kMovement));
    if (moves && m_its->m_flying != CCharClassAttack::Flying::kEither && moves->is_flying() != (m_its->m_flying == CCharClassAttack::Flying::kOnly)) return false;
    if (!distance_is_right(asked)) return false;
    const CEntity* const target = target_of(*asked.m_own);
    if (target && m_its->m_most_height >= 0 && m_its->m_most_height < canonical(target->place.place().y - m_entity->place.place().y)) return false;
    // When it is forced the original asks all presets, but it gets the forced one each time.
    const CAttackPreset* const its = preset(number);
    return (!its || its->allows(asked, *m_its)) && target_is_right();
}

}  // namespace msr::game
