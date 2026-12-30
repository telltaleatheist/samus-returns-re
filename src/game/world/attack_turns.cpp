#include "game/world/attack_turns.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/interpolation_component.h"

namespace msr::game {

using crt::canonical;

namespace {

CAIComponent* ai_of(const CEntity& creature) { return dynamic_cast<CAIComponent*>(creature.way(Way::kAI)); }

template <typename Members>
auto find(Members& members, const CEntity& creature) {
    return std::find_if(members.begin(), members.end(), [&](const AttackTurns::Member& each) { return each.m_own.get() == &creature; });
}

}  // namespace

AttackTurns& attack_turns() {
    static AttackTurns turns;
    return turns;
}

void AttackTurns::join(CEntity& creature) {
    if (find(m_members, creature) == m_members.end()) m_members.append({EntityPointer(&creature)});
}

void AttackTurns::leave(const CEntity& creature) {
    const auto at = find(m_members, creature);
    if (at != m_members.end()) m_members.remove_at(uint32_t(at - m_members.begin()));
}

float AttackTurns::distance_of(const CEntity& creature) const {
    const auto at = find(m_members, creature);
    return at != m_members.end() ? at->m_distance : Member::kFar;
}

void AttackTurns::has_turn(const CEntity& creature) {
    const auto at = find(m_members, creature);
    if (const CAIComponent* const ai = ai_of(creature); at != m_members.end() && ai && ai->m_chosen) at->m_has_turn = true;
}

void AttackTurns::give_up(CEntity& creature, bool given_up) {
    CAIComponent* const ai = ai_of(creature);
    if (!ai) return;
    List<Member>& members = attack_turns().m_members;
    if (const auto at = find(members, creature); at != members.end()) at->m_has_turn = false;
    if (ai->m_chosen) ai->let_attack_go(given_up);
}

// One without an attack at play has no turn, unless its state keeps what it chose.
void AttackTurns::look_after_members() {
    for (Member& each : m_members) {
        CEntity* const own = each.m_own.get();
        if (!own) {
            each.m_distance = Member::kFar, each.m_has_turn = false;
            continue;
        }
        const auto* const part = dynamic_cast<const CAIAttackComponent*>(own->way(Way::kAIAttack));
        CAIComponent* const ai = ai_of(*own);
        if ((part && part->m_attack) || (ai && ai->keeps_attack())) continue;
        if (ai && ai->m_chosen) ai->let_attack_go();
        each.m_has_turn = false;
    }
}

// FIX (A): without a target the original reads through null. Here the distance stays.
void AttackTurns::measure() {
    for (Member& each : m_members) {
        const CEntity* const own = each.m_own.get();
        const CEntity* const target = own ? target_of(*own) : nullptr;
        if (!target) continue;
        const Vector3 there = seen_place(*target), here = seen_place(*own);
        const float x = canonical(there.x - here.x), y = canonical(there.y - here.y);
        each.m_distance = canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
    }
}

// Of those that are in play, the nearest first; of two as near the last one.
std::vector<AttackTurns::Waiting> AttackTurns::in_order() const {
    std::vector<Waiting> waiting;
    for (const Member& each : m_members) {
        const CEntity* const own = each.m_own.get();      // FIX (A): the original reads through null for one that is gone
        const CAIComponent* const ai = own ? ai_of(*own) : nullptr;
        if (!ai || !ai->is_enabled || !ai->entity || !ai->entity->on || !ai->entity->in_play()) continue;
        const float rank = ai->rank(each.m_distance);
        const auto after = std::find_if(waiting.begin(), waiting.end(), [&](const Waiting& other) { return !(other.m_rank < rank); });
        waiting.insert(after, {each.m_own, rank});
    }
    return waiting;
}

void AttackTurns::choose() {
    look_after_members();
    measure();
    for (const Waiting& each : in_order()) {
        if (!(each.m_rank > 0)) return;
        CEntity* const own = each.m_own.get();
        CAIComponent* const ai = own ? ai_of(*own) : nullptr;
        if (ai && ai->choose_ahead()) has_turn(*own);
    }
}

// Left out: the byte at the +0xC61 of the object at *0x0076F320, with which they don't.
void AttackTurns::step(float delta) {
    m_since = canonical(m_since + delta);
    if (cutscene_is_playing() || m_since < m_every) return;
    m_since = canonical(m_since - m_every);
    choose();
}

}  // namespace msr::game
