#include "game/world/entity_lists.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/entity_store.h"
#include "game/world/held_player.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

using crt::canonical;

namespace {

// 1/30 for each of the enemies' groups, 0x00125844: as much as passes until a group's next turn.
constexpr float kLongestStep = 0x1.111112p-5f * 4;

// The last takes its place.
template <class T> void remove_at(List<T>& list, uint32_t index) {
    list[index] = T(list[list.size() - 1]);
    list.resize(list.size() - 1);
}

void delete_or_put_back(CEntity& entity) {
    if (!g_entity_store || !g_entity_store->put_back(entity)) delete &entity;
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

void EntityTable::forget(const CEntity& entity) {
    for (uint32_t i = m_entities.size(); i-- > 0;)
        if (m_entities[i] == &entity) {
            remove_at(m_names, i);
            remove_at(m_entities, i);
        }
}

// One that was renamed can be there twice, and one may delete another: a handle knows.
EntityLists::~EntityLists() {
    std::vector<EntityHandle> all;
    for (const List<CEntity*>* const list : {&m_stepped.m_entities, &m_idle.m_entities})
        for (CEntity* const entity : *list) all.emplace_back(entity);
    for (const std::vector<CEntity*>* const list : {&m_waiting, &m_going})
        for (CEntity* const entity : *list) all.emplace_back(entity);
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
    } else if (!(flags & kLeavingToo)) {
        for (const EntityHandle& handle : m_leaving)
            if (const CEntity* const entity = handle.get(); entity && entity->name == name) {
                found = nullptr;
                break;
            }
    }
    return !found && flags & kScenarioToo && m_scenario ? m_scenario->find(name) : found;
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
        m_leaving.emplace_back(entity);
    stop_waiting(entity);
}

bool EntityLists::drop_enemy(CEntity& entity) {
    const auto drop_from = [&](List<CEntity*>& list) {
        CEntity** const at = list.find(&entity);
        if (at == list.end()) return false;
        remove_at(list, static_cast<uint32_t>(at - list.begin()));
        entity.steps_with_enemies = false;
        return true;
    };
    return drop_from(m_enemies) || std::any_of(m_enemy_groups.begin(), m_enemy_groups.end(), drop_from);
}

void EntityLists::delete_later(CEntity& entity) {
    if (entity.is_going || std::find(m_going.begin(), m_going.end(), &entity) != m_going.end()) return;
    entity.is_going = true;
    m_going.push_back(&entity);
    stop_waiting(&entity);
    stay(&entity);
    attack_turns().leave(entity);
    stop_sounds_of(entity, true, true);
}

// What a part does as its entity goes may have more deleted, so the loop looks at the list's length again.
void EntityLists::delete_those_going() {
    for (size_t i = 0; i < m_going.size(); ++i) {
        CEntity& entity = *m_going[i];
        m_idle.remove(entity.name);
        if (is_enemy(entity)) drop_enemy(entity);
        m_stepped.remove(entity.name);
        if (entity.group) entity.group->remove(&entity);
        attack_turns().leave(entity);
        // FIX (A): where the original forgets one, as after a change of name, and goes on with it when it is freed.
        for (EntityTable* const table : {&m_stepped, &m_idle}) table->forget(entity);
        while (drop_enemy(entity)) {}
        delete_or_put_back(entity);
    }
    m_going.clear();
}

// One that goes back in the store leaves the list by itself. The original, which then looks for its place, goes no further.
void EntityLists::delete_those_waiting() {
    static const StringId kCamera("MainCamera");
    for (size_t i = 0; i < m_waiting.size();) {
        CEntity* const entity = m_waiting[i];
        if (entity->name == kCamera) {
            ++i;
            continue;
        }
        if (m_scenario) m_scenario->remove(entity);
        delete_or_put_back(*entity);
        const auto at = std::find(m_waiting.begin(), m_waiting.end(), entity);
        if (at == m_waiting.end()) return;
        m_waiting.erase(at);
    }
}

// FIX (A): the original forgets those that wait without deleting them, and keeps the one that plays in the list though it goes next.
void EntityLists::delete_all_but_players() {
    std::vector<EntityHandle> all;                       // one may delete another: a handle knows
    for (const List<CEntity*>* const list : {&m_stepped.m_entities, &m_idle.m_entities})
        for (CEntity* const entity : *list) all.emplace_back(entity);
    for (CEntity* const entity : m_waiting) all.emplace_back(entity);
    for (const EntityHandle& handle : all)
        if (CEntity* const entity = handle.get(); entity && !is_a_player(*entity)) delete_later(*entity);
    delete_those_going();
}

void EntityLists::take_out(CEntity& entity) {
    if (is_enemy(entity)) drop_enemy(entity);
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
        // Left out: one whose class has +0x116 steps in cutscenes too (0x00183958). No actor seen in seven of the levels has it.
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
    if (m_scenario) m_scenario->settle();
    delete_those_going();
    for (const EntityHandle& handle : m_leaving)
        if (CEntity* const entity = handle.get()) take_out(*entity);
    m_leaving.clear();
    // Left out: 0x0016D428, on the object at *0x0076F2E0.
    take_in();
}

// The last that has one, not the first.
CEntity* EntityLists::camera() {
    const auto look_at = [this](CEntity* entity) {
        if (entity->way(Way::kCamera)) m_camera = entity;
    };
    if (!m_camera.get()) std::for_each(m_stepped.m_entities.begin(), m_stepped.m_entities.end(), look_at);
    if (!m_camera.get()) std::for_each(m_waiting.begin(), m_waiting.end(), look_at);
    return m_camera.get();
}

void EntityLists::step(float delta, bool with_camera, bool in_main_menu, bool (*cutscene_is_playing)(), void (*change_player)(),
                       void (*place_ear)(const CEntity& camera, const CEntity& player)) {
    count_free_time(delta);
    CEntity* const camera_entity = camera();
    // Left out: 0x0026E0E8, which deletes those without an actor file when the byte +0x139C asks for it.
    m_player_is_stepping = true;
    if (CEntity* const player = m_player.get(); player && player->takes_steps()) player->step(*this, delta);
    m_player_is_stepping = false;
    change_player();
    const bool has_player = m_player.get();
    if (with_camera && camera_entity && camera_entity->takes_steps() && !cutscene_is_playing()) camera_entity->step(*this, delta);
    if (const CEntity* const player = m_player.get(); player && camera_entity && camera_entity->way(Way::kCamera) && !cutscene_is_playing()) place_ear(*camera_entity, *player);
    if (!has_player && !in_main_menu) return;
    List<CEntity*>& stepped = m_stepped.m_entities;
    for (uint32_t i = 0; i < stepped.size(); ++i)
        if (CEntity& entity = *stepped[i]; entity.takes_steps() && !entity.steps_with_enemies)
            entity.step(*this, canonical(entity.time_factor() * delta));
    step_enemies(delta);
}

void EntityLists::step_enemy(CEntity& enemy, float delta) {
    const float owed = canonical(enemy.owed + canonical(enemy.time_factor() * delta));
    enemy.step(*this, kLongestStep < owed ? kLongestStep : owed);
}

// Those in view step each time. The others are shared out among the groups after some steps out of view, and a group steps when it has
// its turn, by all the time that passed.
void EntityLists::step_enemies(float delta) {
    const auto wait = [delta](CEntity& enemy) { enemy.owed = canonical(enemy.owed + canonical(enemy.time_factor() * delta)); };
    const auto smaller = [](const List<CEntity*>& a, const List<CEntity*>& b) { return a.size() < b.size(); };
    for (uint32_t which = 0; which < m_enemy_groups.size(); ++which) {
        List<CEntity*>& group = m_enemy_groups[which];
        for (uint32_t i = 0; i < group.size();) {
            CEntity* const enemy = group[i];
            if (!enemy->is_out_of_view() || !enemy->steps_out_of_view || enemy->steps_always) {
                m_enemies.append(enemy);
                remove_at(group, i);
                continue;
            }
            which == m_enemy_turn ? step_enemy(*enemy, delta) : wait(*enemy);
            ++i;
        }
    }
    // The first of the smallest gets from the first of the biggest.
    List<CEntity*>& smallest = *std::min_element(m_enemy_groups.begin(), m_enemy_groups.end(), smaller);
    List<CEntity*>& biggest = *std::max_element(m_enemy_groups.begin(), m_enemy_groups.end(), smaller);
    while (biggest.size() > smallest.size() + 1) {
        smallest.append(biggest[biggest.size() - 1]);
        biggest.resize(biggest.size() - 1);
    }
    m_enemy_turn = (m_enemy_turn + 1) % static_cast<uint32_t>(m_enemy_groups.size());
    for (uint32_t i = 0; i < m_enemies.size();) {
        CEntity* const enemy = m_enemies[i];
        if (enemy->is_out_of_view() && enemy->steps_out_of_view > 5 && !enemy->steps_always) {
            std::min_element(m_enemy_groups.begin(), m_enemy_groups.end(), smaller)->append(enemy);
            wait(*enemy);
            remove_at(m_enemies, i);
            continue;
        }
        step_enemy(*enemy, delta);
        ++i;
    }
}

}  // namespace msr::game
