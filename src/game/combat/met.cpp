#include "game/combat/met.h"

#include <algorithm>

#include "game/world/billboard_parts.h"
#include "game/world/entity.h"

namespace msr::game {

void AllMet::add(CEntity& whom, const Collider* touched) { m_all.push_back({EntityHandle(&whom), group_met(whom, touched)}); }

bool AllMet::has(const CEntity& whom, const Collider* touched) const {
    const int32_t group = group_met(whom, touched);
    return std::ranges::any_of(m_all, [&](const Met& met) { return met.m_whom.get() == &whom && met.m_group == group; });
}

}  // namespace msr::game
