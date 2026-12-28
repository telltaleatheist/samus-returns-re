#include "game/world/init_selector_attack.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassInitSelectorAttack::s_class = a_class<CCharClassInitSelectorAttack, CCharClassAttack>("CCharClassInitSelectorAttack");
constinit CClass CInitSelectorAttack::s_class = a_class<CInitSelectorAttack, CAttack>("CInitSelectorAttack");

void CCharClassInitSelectorAttack::add_choice(const StringId& action, float ahead, float behind, float target_spins) {
    m_choices.push_back({action, ahead, behind, target_spins});
    m_looks_for = std::max(m_looks_for, behind);
}

bool CCharClassInitSelectorAttack::is_far_enough(const CEntity& own, const CEntity& target) const {
    const float least = m_least >= 0 ? canonical(m_least + target.mC0) : -1.0f, most = m_most >= 0 ? canonical(m_most + target.mC0) : -1.0f;
    const float far = std::fabs(canonical(own.place.place().x - target.place.place().x));
    return (most >= 0 && most < far) || (least >= 0 && far < least);
}

void CCharClassInitSelectorAttack::look_for_room(const CEntity& own, float* ahead, float* behind) const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(own.way(Way::kMovement));
    const auto* const ai = dynamic_cast<const CAIComponent*>(own.way(Way::kAI));
    if (!moves || !ai || !g_level_shapes) return;    // FIX (A): without an AI or a level the original reads through null
    const Vector3 here = own.place.place();
    const auto room = [&](float by) {
        const Vector3& look = moves->look;
        SegmentShape line;
        line.m_from = {here.x, here.y}, line.m_to = {canonical(here.x + canonical(look.x * by)), canonical(here.y + canonical(look.y * by))};
        NearestTouch wall(here);
        float end = line.m_to.x;
        if (g_level_shapes->m_space.test_shape(own.m38 & 0xFFFF, line, place_and_scale({0, 0, 0}, {1, 1, 1}), &wall)) end = wall.m_touch.m_contact.m_at.x;   // 0x005DE3A4
        const bool to_left = by < 0 ? look.x > 0 : look.x < 0;
        if (const std::optional<float> path = ai->path_end(to_left); path && (to_left ? end < *path : end > *path)) end = *path;
        return std::fabs(canonical(here.x - end));
    };
    *behind = room(-m_looks_for);
    *ahead = room(m_looks_for);
}

const CCharClassInitSelectorAttack::Choice* CCharClassInitSelectorAttack::choose(const CEntity& own, const CEntity* target) const {
    constexpr float kNearly = 0.1f;
    float ahead = -1.0f, behind = -1.0f;
    look_for_room(own, &ahead, &behind);
    const auto* const hers = target ? dynamic_cast<const CSamusMovement*>(target->part(StringId("MOVEMENT"))) : nullptr;
    for (const Choice& each : m_choices) {
        if (each.m_target_spins > 0 && !(hers && hers->spin_seconds >= each.m_target_spins)) continue;
        if (each.m_behind <= canonical(behind + kNearly) && each.m_ahead <= canonical(ahead + kNearly)) return &each;
    }
    return nullptr;
}

StringId CCharClassInitSelectorAttack::action(const CEntity& own) const {
    const CEntity* const target = target_of(own);
    if (target && is_far_enough(own, *target)) return m_action;   // FIX (A): without a target the original reads through null
    const Choice* const its = choose(own, target);
    return its ? its->m_action : m_action;
}

void CInitSelectorAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_choices = dynamic_cast<const CCharClassInitSelectorAttack*>(its);
}

bool CInitSelectorAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number) || !m_its_choices) return false;
    const CEntity* const target = target_of(*asked.m_own);
    return (target && m_its_choices->is_far_enough(*asked.m_own, *target)) || m_its_choices->choose(*asked.m_own, target);
}

}  // namespace msr::game
