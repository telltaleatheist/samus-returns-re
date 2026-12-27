#include "game/world/entity_store.h"

#include <algorithm>
#include <string>

#include "game/lua/script_garbage.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

EntityStore* g_entity_store = nullptr;

EntityStore::EntityStore(EntityLists& lists, ActorClasses& classes) : m_lists(lists), m_classes(classes) { g_entity_store = this; }

EntityStore::~EntityStore() {
    for (auto* node = m_kept.first(); node; node = node->next) let_go(*node->value), delete node->value;
    g_entity_store = nullptr;
}

// Left out: the room that it asks for ahead (0x0017F530).
void EntityStore::make(CCharClass& of, bool with_needed) {
    if (has(of.name)) return;
    if (of.is_stored && of.stored > 0) {
        Kept& kept = *new Kept{of.stored, {}};
        m_kept.add(of.name, &kept);
        const std::string name = of.name.c_str();
        for (int32_t i = 0; i < of.stored; ++i) {
            const std::string its = "pool#" + name + "@" + name + std::to_string(i);
            kept.rows.push_back({true, make_entity(m_lists, its.c_str(), &of, kBeginsPlay | kWaitsForGroup | kStaysOff)});
        }
    }
    if (!with_needed) return;
    for (const StringId& needed : of.needs)
        if (CCharClass* const its = has(needed) ? nullptr : m_classes.find(needed)) make(*its, true);
}

// Left out, here and in the next: that nothing is made once the loading is stopped, which who calls them sees to.
void EntityStore::make_all(const List<CCharClass*>& of) {
    if (!m_lists.m_scenario || of.empty()) return;
    for (CCharClass* const one : of)
        if (one) make(*one, true);
    collect_script_garbage();
}

// Left out: the scenario's list of those to pass over, from a file (.bmsel) that no level has.
void EntityStore::make_of_each_class() {
    for (auto* node = m_classes.first(); node; node = node->next) make(*node->value, false);
    collect_script_garbage();
}

CEntity* EntityStore::take(const StringId& name) {
    auto* const node = m_kept.find(name);
    if (!node || node->value->at_rest <= 0) return nullptr;
    Kept& kept = *node->value;
    const auto row = std::find_if(kept.rows.begin(), kept.rows.end(), [](const Row& one) { return one.at_rest; });
    if (row == kept.rows.end()) return nullptr;
    --kept.at_rest;
    row->at_rest = false;
    CEntity& entity = *row->entity;
    entity.prepare_parts();
    entity.make_kept_calls();
    entity.turn(true);
    for (uint32_t i = 0; i < entity.parts.size(); ++i) entity.parts[i]->enable(true);
    entity.show(true);
    m_lists.add(&entity);
    if (m_lists.m_scenario) m_lists.m_scenario->add_later(entity);   // FIX (A): the original goes on without one
    return &entity;
}

bool EntityStore::rests(const CEntity& entity) const {
    const auto* const node = entity.actor_class ? m_kept.find(entity.actor_class->name) : nullptr;
    return node && std::ranges::any_of(node->value->rows, [&entity](const Row& row) { return row.at_rest && row.entity == &entity; });
}

bool EntityStore::put_back(CEntity& entity) {
    auto* const node = entity.actor_class ? m_kept.find(entity.actor_class->name) : nullptr;
    if (!node) return false;
    Kept& kept = *node->value;
    const auto row = std::find_if(kept.rows.begin(), kept.rows.end(), [&](const Row& one) { return one.entity == &entity; });
    if (row == kept.rows.end()) return false;
    if (row->at_rest) return true;
    ++kept.at_rest;
    row->at_rest = true;
    entity.turn(false);
    entity.put_away();
    m_lists.remove(&entity);
    if (entity.group) entity.group->remove_later(entity);
    return true;
}

void EntityStore::let_go(Kept& kept) {
    for (const Row& row : kept.rows) {
        if (row.at_rest)
            delete row.entity;
        else
            m_lists.delete_later(*row.entity);
    }
    kept.rows.clear();
}

void EntityStore::drop(const StringId& name, Kept& kept) {
    let_go(kept);
    m_kept.remove(name);
    delete &kept;
}

bool EntityStore::delete_used(const StringId& name) {
    auto* const node = m_kept.find(name);
    if (!node) return false;
    bool any = false;
    for (const Row& row : node->value->rows)
        if (!row.at_rest && !row.entity->is_going) m_lists.delete_later(*row.entity), any = true;
    if (const CCharClass* const of = m_classes.find(name))
        for (const StringId& needed : of->needs) delete_used(needed);
    return any;
}

void EntityStore::forget(const StringId& name) {
    auto* const node = m_kept.find(name);
    if (!node) return;
    if (const CCharClass* const of = m_classes.find(name))
        for (const StringId& needed : of->needs) forget(needed);
    drop(StringId(name), *node->value);
}

void EntityStore::forget_unused() {
    for (bool again = true; again;) {
        again = false;
        for (auto* node = m_kept.first(); node;) {
            auto* const next = node->next;
            const CCharClass* const of = m_classes.find(node->key);
            if (of && of->users == static_cast<int32_t>(node->value->rows.size())) drop(StringId(node->key), *node->value), again = true;
            node = next;
        }
    }
}

}  // namespace msr::game
