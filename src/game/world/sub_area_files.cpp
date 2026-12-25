// The packs and actor files of a sub-area: what must come and what may go, and the change. docs/sub-areas.md, "Packs and actor files".
#include <algorithm>
#include <string>
#include <string_view>

#include "game/file/pack_manager.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/level_loading_steps.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using Names = List<StringId>;

bool has(const Names& names, const StringId& name) { return std::find(names.begin(), names.end(), name) != names.end(); }

void remove_first(Names& names, const StringId& name) {
    names.remove_at(static_cast<uint32_t>(std::find(names.begin(), names.end(), name) - names.begin()));
}

bool all_in(const Names& these, const Names& those) {
    return std::all_of(these.begin(), these.end(), [&](const StringId& name) { return has(those, name); });
}

void append_missing(const Names& from, const Names& in, Names& to) {
    for (const StringId& name : from)
        if (!has(in, name)) to.append(name);
}

bool says(const StringId& name, std::string_view part) { return std::string_view(name.c_str()).find(part) != std::string_view::npos; }

// A cutscene that isn't one: the text at 0x00707D10. One without a name doesn't count as that.
bool is_none(const StringId& cutscene) { return std::string_view(cutscene.c_str()) == "[empty]"; }

// "<folder>/cs01_discardables.pkg": "cs01"
std::string cutscene_of(const StringId& twin) {
    const std::string path = twin.c_str();
    const size_t from = path.rfind('/') + 1;
    return path.substr(from, path.find("_discardables.pkg") - from);
}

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

void SubAreas::drop_twins(file::PackManager& packs) {
    Names& loaded = m_loaded.m_packs;
    for (uint32_t i = 0; i < loaded.size();) {
        if (says(loaded[i], "_discardables") && packs.unmount(loaded[i], false))
            loaded.remove_at(i), i = 0;
        else
            ++i;
    }
    packs.sweep();
}

void SubAreas::drop_files(file::PackManager& packs) {
    end_filmed_camera();
    for (const StringId& name : m_loaded.m_cutscenes) drop_cutscene(name);
    for (const StringId& name : m_loaded.m_actor_files) let_stored_entities_go(name);
    delete_entities_going();
    for (const StringId& name : m_loaded.m_actor_files) forget_stored_entities(name);
    delete_entities_going();
    let_effects_go();
    let_all_stored_entities_go();
    delete_entities_going();
    stop_level_sounds();
    free_put_off_drawing();
    for (uint32_t i = m_loaded.m_packs.size(); i-- > 0;) packs.unmount(m_loaded.m_packs[i], false);
    packs.sweep();
    m_loaded.clear();
}

void SubAreas::change_files(file::PackManager& packs, ActorClasses& classes) {
    let_effects_go();
    for (const StringId& name : m_go.m_cutscenes) drop_cutscene(name), remove_first(m_loaded.m_cutscenes, name);
    for (const StringId& name : m_go.m_actor_files) let_stored_entities_go(name), remove_first(m_loaded.m_actor_files, name);
    delete_entities_going();
    for (const StringId& name : m_go.m_actor_files) forget_stored_entities(name);
    delete_entities_going();
    let_effects_go();
    stop_level_sounds();
    stop_filmed_camera();
    settle_scenario();
    free_put_off_drawing();

    for (uint32_t i = m_go.m_packs.size(); i-- > 0;) {
        const StringId& pack = m_go.m_packs[i];
        if (packs.unmount(pack, false) || !packs.is_mounted(pack)) remove_first(m_loaded.m_packs, pack);
    }
    if (!m_come.m_packs.empty()) {
        packs.sweep();
        for (uint32_t i = 0; i < m_come.m_packs.size();) {
            const StringId pack = m_come.m_packs[i], twin = file::twin_of(pack);
            if (says(pack, "cutscene")) {
                ++i;
                continue;
            }
            packs.request(pack);
            packs.request(twin);
            m_loaded.m_packs.append(pack);
            m_loaded.m_packs.append(twin);
            remove_first(m_come.m_packs, pack);
            i = 0;
            packs.serve();
        }
    }
    if (!m_come.m_actor_files.empty()) {
        List<CCharClass*> read;
        for (const StringId& name : m_come.m_actor_files) read.append(classes.use(name));
        store_entities(read);
        for (CCharClass* const one : read)
            if (one) classes.let_go(*one);
        for (const StringId& name : m_come.m_actor_files) m_loaded.m_actor_files.append(name);
    }
    drop_twins(packs);

    // What is left are the cutscenes' packs, which wait locked until they are played.
    while (!m_come.m_packs.empty()) {
        const StringId pack = m_come.m_packs[0], twin = file::twin_of(pack);
        packs.request(pack);
        packs.request(twin);
        packs.serve();
        packs.lock(pack, true);
        packs.lock(twin, true);
        const std::string its = cutscene_of(twin);
        for (const StringId& name : m_come.m_cutscenes)
            if (!is_none(name) && says(name, its)) load_cutscene(name), m_loaded.m_cutscenes.append(name);
        m_loaded.m_packs.append(pack);
        remove_first(m_come.m_packs, pack);
        packs.unmount(twin, false);
    }
    drop_twins(packs);
    m_come.clear(), m_go.clear();
}

}  // namespace msr::game
