// The packs and actor files of a sub-area: what must come and what may go. docs/sub-areas.md, "Packs and actor files".
#include <algorithm>
#include <string>
#include <string_view>

#include "game/world/entity.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using Names = List<StringId>;

bool has(const Names& names, const StringId& name) { return std::find(names.begin(), names.end(), name) != names.end(); }

bool all_in(const Names& these, const Names& those) {
    return std::all_of(these.begin(), these.end(), [&](const StringId& name) { return has(those, name); });
}

void append_missing(const Names& from, const Names& in, Names& to) {
    for (const StringId& name : from)
        if (!has(in, name)) to.append(name);
}

// A cutscene that isn't one: the text at 0x00707D10. One without a name doesn't count as that.
bool is_none(const StringId& cutscene) { return std::string_view(cutscene.c_str()) == "[empty]"; }

}  // namespace

// The setup's, and what the spawn points make that are in its group of actors.
Names actor_files_of(const SubAreaState& state, const ScenarioEntities* scenario) {
    static const StringId kSpawnPoint("SPAWNPOINT");
    Names files;
    const SubAreaSetup* const setup = state.setup();
    if (setup) files = setup->m_actor_files;
    for (uint32_t i = files.size(); i-- > 0;)
        if (files[i].empty()) files.remove_at(i);
    const ScenarioEntities::Handles* const group = scenario && setup ? scenario->find_group(group_of_part(*state.m_area, setup, kActorsPart)) : nullptr;
    if (!group) return files;
    for (const EntityHandle& handle : *group) {
        const CEntity* const entity = handle.get();
        const auto* const point = entity ? dynamic_cast<const CSpawnPointComponent*>(entity->part(kSpawnPoint)) : nullptr;
        if (point && !point->makes.empty() && !has(files, point->makes)) files.append(point->makes);
    }
    return files;
}

Names packs_of(const SubAreaState& state, const data::PackSets& sets) {
    Names packs;
    const SubAreaSetup* const setup = state.setup();
    if (!setup) return packs;
    const StringId& set = setup->m_pack.empty() ? state.m_area->m_pack : setup->m_pack;
    if (const auto* const its = set.empty() ? nullptr : sets.find(set.c_str()))
        for (const std::string& pack : *its) packs.append(StringId(pack.c_str()));
    return packs;
}

void SubAreas::plan_files(const SubAreaState& to, const ScenarioEntities* scenario, const data::PackSets& sets) {
    m_come.clear(), m_go.clear();
    const SubAreaSetup* const setup = to.setup();
    const Names files = actor_files_of(to, scenario), packs = packs_of(to, sets);
    if (!all_in(files, m_loaded.m_actor_files) || !all_in(m_loaded.m_actor_files, files)) {   // then everything is changed
        m_come.m_actor_files = files;
        m_go.m_actor_files = m_loaded.m_actor_files;
        if (setup) m_come.m_cutscenes = setup->m_cutscenes;
        m_go.m_cutscenes = m_loaded.m_cutscenes;
        if (!packs.empty()) m_come.m_packs = packs, m_go.m_packs = m_loaded.m_packs;
        return;
    }
    const Names none, &cutscenes = setup ? setup->m_cutscenes : none;
    for (const StringId& name : m_loaded.m_cutscenes)
        if (!is_none(name) && !has(cutscenes, name)) m_go.m_cutscenes.append(name);
    for (const StringId& name : cutscenes)
        if (!is_none(name) && !has(m_loaded.m_cutscenes, name)) m_come.m_cutscenes.append(name);
    if (packs.empty()) return;
    append_missing(m_loaded.m_packs, packs, m_go.m_packs);
    append_missing(packs, m_loaded.m_packs, m_come.m_packs);
}

}  // namespace msr::game
