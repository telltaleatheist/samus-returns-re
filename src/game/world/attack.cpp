#include "game/world/attack.h"

#include <cmath>
#include <optional>

#include "crt/arm_float.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_settings.h"
#include "game/world/ball_movement.h"
#include "game/world/boss_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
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

void CAttack::distances(int32_t number, float* least, float* most) const {
    *least = *most = -1.0f;
    if (!m_entity || !m_its || !dynamic_cast<const CAttackPreset_Default*>(preset(number))) return;
    const CEntity* const target = target_of(*m_entity);
    const float half = target ? target->mC0 : 0.0f, near = m_its->least_distance(*m_entity), far = m_its->most_distance(*m_entity);
    if (near >= 0) *least = canonical(near + half);
    if (far >= 0) *most = canonical(far + half);
}

StringId CAttack::action(CEntity& own) const { return m_its ? m_its->action(own) : StringId(""); }

// Its action has "Ignore Attack", which may say to count no longer once that is over. @ 0x005E2D70
static bool action_keeps_from_attack(const CEntity& own) {
    static const StringId kKeeps("KeepApplyingAfterAnimationIsFinished");
    if (!action_has(own, "Ignore Attack")) return false;
    const ActionCall::Span* const its = action_tag(own, "Ignore Attack");
    const CAnimationComponent* const animation = animation_of(own);
    bool keeps = true;
    if (its && its->arguments && animation && animation->is_over()) its->arguments->get(kKeeps.hash(), &keeps);
    return keeps;
}

bool CAttack::ai_lets(const AttackAsked& asked) const {
    const CAIComponent& ai = *ai_of(*asked.m_own);
    if (!ai.m_forced_attack.empty() && !(ai.m_forced_attack == m_its->m_name)) return false;
    if (!ai.may_attack() || action_keeps_from_attack(*asked.m_own) || ai.m_no_attacks || ai.m8C4 > 0 || ai.m8C8) return false;
    if ((m_its->m_reaches_target && !ai.m_reached) || (m_its->m_after_pause && !(ai.m1A4 <= 0))) return false;

    const CEntity* const target = target_of(*asked.m_own);
    const float outside = canonical(m_entity->mC0 + (target ? target->mC0 : 0.0f));
    const bool near = 0 < m_its->m_near_enough && asked.m_near < canonical(outside + m_its->m_near_enough);
    if (!near && !(is_long_enough(ai.m2C4, m_its->m_after_2C4) && is_long_enough(ai.m2C8, m_its->m_after_2C8))) return false;
    if (!is_long_enough(ai.m2CC, m_its->m_after_2CC) || !is_long_enough(ai.m_electrified_for, m_its->m_electrified_for)) return false;
    if (const CGrabComponent* const holds = grab_of(*asked.m_own); holds && 0 < m_its->m_after_hold && ai.m_forced_attack.empty())
        if ((holds->is_in_grab() ? 0.0f : holds->m_free_seconds) < m_its->m_after_hold) return false;
    if (0 < m_its->m_after_begin && ai.m_done.empty() && !(ai.m198 > m_its->m_after_begin)) return false;
    return !m_its->m_on_screen || ai.m_on_screen_for >= m_its->m_on_screen_for;
}

float CAttack::from_middle(float distance) const {
    const CEntity* const target = target_of(*m_entity);
    return distance >= 0 ? canonical(distance + (target ? target->mC0 : 0.0f)) : -1.0f;
}

bool CAttack::is_in_reach(const AttackAsked& asked, float near, float far) const {
    const float least = from_middle(m_its->least_distance(*m_entity)), most = from_middle(m_its->most_distance(*m_entity));
    const bool near_enough = most < 0 || far < 0 || far <= most;
    const bool far_enough = least < 0 || near < 0 || least <= near;
    const bool right = far_enough && near_enough, may_be_wrong = !(least < 0) && (most < 0 || far_enough);
    return right || (may_be_wrong && was_stopped(asked));
}

bool CAttack::was_stopped(const AttackAsked& asked) const {
    const auto* const moves = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    return moves && moves->shows == 6 && ai_of(*asked.m_own)->m_chosen == this;
}

// For one that goes along the ground: the target isn't farther past the end of its path ahead than the attack reaches; and one that is too near to
// the end behind it to go back as far as it must doesn't attack a target that is nearer than what it lacks.
bool CAttack::path_is_right(const AttackAsked& asked) const {
    const float least = from_middle(m_its->least_distance(*m_entity)), most = from_middle(m_its->most_distance(*m_entity));
    const CEntity* const target = target_of(*asked.m_own);
    const auto* const moves = dynamic_cast<const CMovementComponent*>(asked.m_own->way(Way::kMovement));
    if (!target || !moves) return true;
    const CAIComponent& ai = *ai_of(*asked.m_own);
    const float here = asked.m_own->place.place().x, there = target->place.place().x;
    const bool to_left = moves->look.x < 0;
    if (most > 0)
        if (const std::optional<float> end = ai.path_end(to_left); end && (to_left ? there < *end : there > *end) && std::fabs(canonical(there - *end)) > most) return false;
    if (least > 0)
        if (const std::optional<float> end = ai.path_end(!to_left)) {
            const float lacks = canonical(least - std::fabs(canonical(here - *end)));
            if (lacks > 0 && lacks > std::fabs(canonical(there - here))) return was_stopped(asked);
        }
    return true;
}

bool CAttack::target_is_right() const {
    const CEntity* const target = target_of(*m_entity);
    const uint32_t wanted = m_its->m_target_is;
    if (!target || !wanted) return true;
    using C = CCharClassAttack;
    const auto* const moves = dynamic_cast<const CMovementComponent*>(target->way(Way::kMovement));
    if (moves && (((wanted & C::kInAir) && !moves->in_air) || ((wanted & C::kOnGround) && moves->in_air))) return false;
    if ((wanted & C::kNotBall) && dynamic_cast<const CMorphBallMovement*>(moves)) return false;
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
    if (const auto* const boss = dynamic_cast<const CBossAIComponent*>(m_entity->way(Way::kAI)); boss && 0 < m_its->m_after_fight_began && boss->m_fights_for < m_its->m_after_fight_began) return false;
    if (!is_in_reach(asked, asked.m_near, asked.m_far) || !path_is_right(asked)) return false;
    const CEntity* const target = target_of(*asked.m_own);
    if (target && m_its->m_most_height >= 0 && m_its->m_most_height < canonical(target->place.place().y - m_entity->place.place().y)) return false;
    // When it is forced the original asks all presets, but it gets the forced one each time.
    const CAttackPreset* const its = preset(number);
    if ((its && !its->allows(asked, *m_its)) || !target_is_right()) return false;
    return m_its->m_sight == Sight::kNone || !target || ai_of(*asked.m_own)->sees(m_its->m_sight, m_its->m_line);
}

bool CAttack::place_on_path(float length, Vector3* there) const {
    const auto* const moves = m_entity ? dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kMovement)) : nullptr;
    const CAIComponent* const ai = m_entity ? ai_of(*m_entity) : nullptr;
    if (!moves || !ai || ai->m_path.lines() == 0) return false;
    const GroundPath& path = ai->m_path;
    const bool onward = moves->walk.goes_onward() != (length < 0);
    length = std::fabs(length);
    float share;
    Vector2 at{0, 0};
    const int32_t begins = path.nearest(plane::xy(m_entity->place.place()), &share, &at);
    if (begins < 0) return false;
    const auto far = [](const Vector2& way) { return canonical(std::sqrt(plane::dot(way, way))); };
    uint32_t number = uint32_t(begins);
    GroundPath::Line line = path.line(number);
    length = canonical(length - far(plane::minus(onward ? line.to : line.from, at)));
    while (!(length <= 0)) {
        const uint32_t last = path.lines() - 1;
        if (!path.m_closed && number == (onward ? last : 0)) return false;
        number = onward ? (number == last ? 0 : number + 1) : number == 0 ? last : number - 1;
        line = path.line(number);
        length = canonical(length - far(plane::minus(line.to, line.from)));
    }
    float along = canonical(canonical(length / far(plane::minus(line.to, line.from))) + 1.0f);
    if (!onward) along = canonical(1.0f - along);
    const Vector2 way = plane::minus(line.to, line.from);
    *there = {canonical(line.from.x + canonical(along * way.x)), canonical(line.from.y + canonical(along * way.y)), 0};
    return true;
}

}  // namespace msr::game
