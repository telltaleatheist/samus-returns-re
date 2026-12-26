#include "game/world/faction_component.h"

#include "game/base/memory_stream.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"

namespace msr::game {

constinit CClass CFactionComponent::s_class = a_class<CFactionComponent, CComponent>("CFactionComponent");

void CFactionComponent::set_params(MemoryStream& given) {
    CComponent::set_params(given);
    char name[MemoryStream::kText + 1];
    given.read_text(name);
    if (m_side != Side::kNone) return;
    const String its(name);
    if (its == "Players") m_side = Side::kPlayers;
    else if (its == "Neutral") m_side = Side::kNeutral;
    else if (its == "Enemies") m_side = Side::kEnemies;
    else return;
    m_name = its;
}

Side side_of(const CEntity& entity) {
    const CComponent* const its = entity.way(Way::kFaction);
    return its && is_a(*its, &CFactionComponent::s_class) ? static_cast<const CFactionComponent*>(its)->m_side : Side::kNone;
}

}  // namespace msr::game
