#include <algorithm>
#include <vector>

#include "game/world/scenario_entities.h"
#include "game/world/sub_areas.h"

namespace msr::game {

const StringId& loose_actors() {
    static const StringId name("eg_SubArea__NO_SUBAREA_RUNTIME");
    return name;
}

void gather_loose_actors(SubAreas& sub_areas, ScenarioEntities& scenario) {
    std::vector<CEntity*> loose;
    for (const EntityHandle& handle : scenario.m_actors)
        if (CEntity* const actor = handle.get()) loose.push_back(actor);
    for (const SubAreaState& state : sub_areas)
        for (const SubAreaSetup& setup : state.m_area->m_setups)
            for (const SubAreaPart part : {kActorsPart, kAreaActorsPart, kSetupActorsPart}) {
                const ScenarioEntities::Handles* const group = scenario.find_group(group_of_part(*state.m_area, &setup, part));
                if (!group) continue;
                for (const EntityHandle& handle : *group)
                    if (const auto at = std::find(loose.begin(), loose.end(), handle.get()); at != loose.end()) loose.erase(at);
            }
    if (loose.empty()) return;
    ScenarioEntities::Handles& group = scenario.make_group(loose_actors());
    for (CEntity* const actor : loose) group.emplace_back(actor);
}

}  // namespace msr::game
