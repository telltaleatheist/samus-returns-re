#include "game/world/attack_turns.h"

#include <algorithm>

namespace msr::game {

namespace {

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

}  // namespace msr::game
