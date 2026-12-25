#include "game/world/entity_lists.h"

#include <algorithm>

namespace msr::game {
namespace {

// The last takes its place.
template <class T> void remove_at(List<T>& list, uint32_t index) {
    list[index] = T(list[list.size() - 1]);
    list.resize(list.size() - 1);
}

bool is_enemy(const CEntity& entity) { return entity.actor_class && !entity.actor_class->not_enemy; }

}  // namespace

uint32_t EntityTable::index_of(const StringId& name) const {
    return static_cast<uint32_t>(std::find(m_names.begin(), m_names.end(), name) - m_names.begin());
}

CEntity* EntityTable::find(const StringId& name) const {
    const uint32_t index = index_of(name);
    return index < m_names.size() ? m_entities.begin()[index] : nullptr;
}

void EntityTable::add(const StringId& name, CEntity* entity) {
    m_names.append(name);
    m_entities.append(entity);
}

void EntityTable::remove(const StringId& name) {
    const uint32_t index = index_of(name);
    if (index == m_names.size()) return;
    remove_at(m_names, index);
    remove_at(m_entities, index);
}

// One that was renamed can be there twice, and one may delete another: a handle knows.
EntityLists::~EntityLists() {
    std::vector<EntityHandle> all;
    for (const List<CEntity*>* const list : {&m_stepped.m_entities, &m_idle.m_entities})
        for (CEntity* const entity : *list) all.emplace_back(*entity);
    for (CEntity* const entity : m_waiting) all.emplace_back(*entity);
    for (const EntityHandle& handle : all) delete handle.get();
}

CEntity* EntityLists::find(const StringId& name, uint8_t flags) const {
    if (name.empty()) return nullptr;
    CEntity* found = m_stepped.find(name);
    if (!found) found = m_idle.find(name);
    if (!found) {
        if (flags & kWaitingToo)
            for (CEntity* const entity : m_waiting)
                if (entity->name == name) return entity;
        return nullptr;
    }
    if (!(flags & kLeavingToo))
        for (const EntityHandle& handle : m_leaving)
            if (const CEntity* const entity = handle.get(); entity && entity->name == name) return nullptr;
    return found;
}

bool EntityLists::is_taken(const std::string& name) const {
    const StringId id(name.c_str());
    return m_stepped.has(id) || m_idle.has(id) ||
           std::any_of(m_waiting.begin(), m_waiting.end(), [&](const CEntity* entity) { return name == entity->name.c_str(); });
}

// So "door_left" becomes "door_1".
std::string EntityLists::free_name(const char* wanted) const {
    std::string name = wanted;
    for (int number = 1; is_taken(name); ++number) name = name.substr(0, name.rfind('_')) + "_" + std::to_string(number);
    return name;
}

void EntityLists::stay(const CEntity* entity) {
    const auto at = std::find_if(m_leaving.begin(), m_leaving.end(), [&](const EntityHandle& handle) { return handle.get() == entity; });
    if (at != m_leaving.end()) m_leaving.erase(at);
}

void EntityLists::stop_waiting(const CEntity* entity) {
    const auto at = std::find(m_waiting.begin(), m_waiting.end(), entity);
    if (at != m_waiting.end()) m_waiting.erase(at);
}

void EntityLists::add(CEntity* entity) {
    if (!entity || entity->is_going) return;
    if (!find(entity->name, kWaitingToo | kLeavingToo)) m_waiting.push_back(entity);
    stay(entity);
}

void EntityLists::remove(CEntity* entity) {
    if (!entity || (entity->is_going && !entity->mE4)) return;
    if (std::none_of(m_leaving.begin(), m_leaving.end(), [&](const EntityHandle& handle) { return handle.get() == entity; }))
        m_leaving.emplace_back(*entity);
    stop_waiting(entity);
}

void EntityLists::take_out(CEntity& entity) {
    if (is_enemy(entity))
        if (CEntity** const at = m_enemies.find(&entity); at != m_enemies.end()) {   // @ 0x0014E030
            remove_at(m_enemies, static_cast<uint32_t>(at - m_enemies.begin()));
            entity.steps_with_enemies = false;
        }
    m_stepped.remove(entity.name);
    m_idle.remove(entity.name);
    stop_waiting(&entity);
}

// The parts may add entities to the list meanwhile, so the loop looks at its length again.
void EntityLists::take_in() {
    std::vector<CEntity*> came;
    for (size_t i = 0; i < m_waiting.size(); ++i) {
        CEntity* const entity = m_waiting[i];
        came.push_back(entity);
        stay(entity);
        const CCharClass* const of = entity->actor_class;
        // Left out: one whose class has +0x116 is given to the object at *0x0076F320 (0x00183958).
        if (of && of->mE4) {
            m_idle.add(entity->name, entity);
            if (CComponent* const model = entity->way(Way::kModelUpdater)) model->step(0);
            continue;
        }
        m_stepped.add(entity->name, entity);
        if (is_enemy(*entity)) {                         // @ 0x0014E298
            entity->steps_with_enemies = true;
            m_enemies.append(entity);
        }
    }
    m_waiting.clear();
    for (CEntity* const entity : came)
        if (entity->is_new) entity->begin_play();
}

void EntityLists::settle() {
    // Left out: the scenario's own (0x001581D0, 0x00140630), those that are deleted (0x0014428C), and 0x0016D428 between the two.
    for (const EntityHandle& handle : m_leaving)
        if (CEntity* const entity = handle.get()) take_out(*entity);
    m_leaving.clear();
    take_in();
}

}  // namespace msr::game
