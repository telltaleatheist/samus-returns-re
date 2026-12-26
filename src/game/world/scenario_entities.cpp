#include "game/world/scenario_entities.h"

#include <algorithm>

#include "game/reflection/class_table.h"
#include "game/world/entity_lists.h"

namespace msr::game {
namespace {

using Pointers = ScenarioEntities::Pointers;

Pointers::iterator place_of(Pointers& list, const CEntity* entity) {
    return std::find_if(list.begin(), list.end(), [&](const EntityPointer& handle) { return handle.get() == entity; });
}

// @ 0x001DCC04
void drop(Pointers& list, const CEntity* entity) {
    if (const auto at = place_of(list, entity); at != list.end()) list.erase(at);
}

}  // namespace

void ScenarioEntities::add(CEntity* entity) {
    if (!entity) return;
    drop(m_leaving, entity);
    if (entity->group || place_of(m_inside, entity) != m_inside.end()) return;
    (m_inside.size() < kRoom ? m_inside : m_unlisted).emplace_back(entity);   // one more is in play all the same
    entity->enter(this);
}

void ScenarioEntities::remove(CEntity* entity) {
    if (!entity) return;
    for (Pointers* const list : {&m_inside, &m_unlisted, &m_leaving, &m_arriving}) drop(*list, entity);
    entity->enter(nullptr);
}

void ScenarioEntities::add_later(CEntity& entity) {
    drop(m_leaving, &entity);
    if (place_of(m_arriving, &entity) == m_arriving.end() && m_arriving.size() < kRoom) m_arriving.emplace_back(&entity);
}

void ScenarioEntities::remove_later(CEntity& entity) {
    drop(m_arriving, &entity);
    if (place_of(m_leaving, &entity) == m_leaving.end() && m_leaving.size() < kRoom) m_leaving.emplace_back(&entity);
}

// What the parts are told may change the lists.
void ScenarioEntities::settle() {
    while (!m_leaving.empty()) {
        if (CEntity* const entity = m_leaving.front().get())
            remove(entity);
        else
            m_leaving.erase(m_leaving.begin());          // FIX (A): deleted meanwhile, which the original doesn't know
    }
    for (size_t i = 0; i < m_arriving.size(); ++i) add(m_arriving[i].get());
    m_arriving.clear();
}

CEntity* ScenarioEntities::find(const StringId& name) const {
    for (const EntityHandle& handle : m_actors)
        if (CEntity* const entity = handle.get(); entity && !entity->is_going && entity->name == name) return entity;
    return nullptr;
}

ScenarioEntities::Handles& ScenarioEntities::make_group(const StringId& name) {
    std::erase_if(m_groups, [&](const auto& each) { return each.first == name; });
    return m_groups.emplace_back(name, Handles()).second;
}

const ScenarioEntities::Handles* ScenarioEntities::find_group(const StringId& name) const {
    for (const auto& [its_name, members] : m_groups)
        if (its_name == name) return &members;
    return nullptr;
}

bool ScenarioEntities::turn_group(const StringId& name, bool on) {
    if (m_takes_group) {
        const Handles* const group = find_group(name);
        for (size_t i = group ? group->size() : 0; i-- > 0;) {
            CEntity* const entity = (*group)[i].get();
            if (!entity || entity->is_going) continue;
            if ((entity->group == this) != on) change(*entity, on, false);
            if ((m_lists->find(entity->name, EntityLists::kWaitingToo) != nullptr) != on) change(*entity, on, true);
        }
        m_takes_group = false;
    }
    return go_on();
}

bool ScenarioEntities::turn_group(const StringId& name, bool on, const StringId& staying, bool all_that_spawn) {
    static const StringId kSpawnPoint("SPAWNPOINT"), kSpawnGroup("SPAWNGROUP");
    const Handles* const others = find_group(staying);
    if (!others) return turn_group(name, on);
    if (m_takes_group) {
        const Handles* const group = find_group(name);
        size_t left = others->size();   // of the others, from the last
        for (size_t i = group ? group->size() : 0; i-- > 0;) {
            CEntity* const entity = (*group)[i].get();
            if (!entity || entity->is_going) continue;
            const auto has = [entity](const StringId& name, const char* of) {
                const CComponent* const part = entity->part(name);
                return part && is_a(*part, class_table().find(StringId(of)));
            };
            const bool always = all_that_spawn && (has(kSpawnPoint, "CSpawnPointComponent") || has(kSpawnGroup, "CSpawnGroupComponent"));
            const CEntity* other = nullptr;
            for (; left && !always; --left) {
                other = (*others)[left - 1].get();
                if (other && other->name.hash() <= entity->name.hash()) break;
            }
            if (other == entity) continue;
            const bool is_here = entity->group == this;
            if (!on && !is_here) continue;
            if (is_here != on) change(*entity, on, false);
            if ((m_lists->find(entity->name, EntityLists::kWaitingToo) != nullptr) != on) change(*entity, on, true);
        }
        m_takes_group = false;
    }
    return go_on();
}

bool ScenarioEntities::go_on() {
    if (!step_queue()) return false;
    m_takes_group = true;
    return true;
}

// Once there is a player only what a trigger is, and what goes, is done at once.
void ScenarioEntities::change(CEntity& entity, bool adds, bool of_game) {
    const Change wanted{&entity, adds, of_game};
    if (adds && m_lists->m_player.get() && !entity.way(Way::kTrigger))
        m_queue.push_back(wanted);
    else
        make(wanted);
}

// FIX (A): one that was deleted while it was queued is null here. The original goes on with the freed one.
void ScenarioEntities::make(const Change& change) {
    CEntity* const entity = change.entity.get();
    if (change.of_game)
        change.adds ? m_lists->add(entity) : m_lists->remove(entity);
    else
        change.adds ? add(entity) : remove(entity);
}

// A quarter of the queue at a time, 64 at the least, less one. What is queued meanwhile goes with the rest when the last is done.
bool ScenarioEntities::step_queue() {
    const auto count = static_cast<uint32_t>(m_queue.size());
    for (uint32_t left = std::max(count / 4, 64u); --left && m_next < count;) {
        const Change next = m_queue[m_next++];
        make(next);
    }
    if (m_next < count) return false;
    m_next = 0;
    m_queue.clear();
    return true;
}

}  // namespace msr::game
