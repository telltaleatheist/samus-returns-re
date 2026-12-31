#include "game/world/arenas.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/metroid_radar.h"
#include "game/minimap/minimap.h"
#include "game/tunables/world_tunables.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"
#include "game/world/trigger_component.h"

namespace msr::game {

using crt::canonical;

namespace {

int32_t any_of(size_t count) { return count ? static_cast<int32_t>(static_cast<uint32_t>(crt::random() & 0x7FFF) % static_cast<uint32_t>(count)) : 0; }

// The place where she sets off the group: "SG_..." has "TG_...".
void turn_trigger(const CSpawnGroupComponent& of, bool on) {
    const std::string name = of.entity->name.c_str();
    const CEntity* const its = game_entities().find(StringId(("TG" + (name.size() > 2 ? name.substr(2) : "")).c_str()), EntityLists::kAsScripts);
    auto* const trigger = its ? dynamic_cast<CTriggerComponent*>(its->way(Way::kTrigger)) : nullptr;
    if (trigger) on ? trigger->enable_trigger() : trigger->disable_trigger();
}

}  // namespace

// The Metroid finder's mark goes with it, but not from the arena where it is just now.
void forget_place(const CSpawnGroupComponent& group) {
    auto* const level = static_cast<Scenario*>(game_entities().m_scenario);
    if (const Arena* const its = level ? level->m_arenas.find(StringId(group.arena())) : nullptr; its && (its->m_all_dead || its->m_selected.get() != &group)) {
        if (!its->m_all_dead) g_game->m_board.set(section_of_level(), StringId((std::string("entity_") + group.entity->name.c_str() + "_discovered").c_str()), false);
        if (g_minimap) g_minimap->metroid_is_gone(group.entity->name);
    }
    if (g_minimap && g_minimap->m_shown) g_minimap->m_shown->find_metroid(group.entity->name);
}

StringId of_arena(const char* arena, const char* end) { return StringId((std::string("Arena_") + arena + end).c_str()); }

Arena::Arena(const StringId& name)
    : m_name(name), m_kept_all_dead(of_arena(name.c_str(), "_AllDead")), m_kept_previous(of_arena(name.c_str(), "_PREV_SG")), m_kept_selected(of_arena(name.c_str(), "_SG")), m_kept_intro(of_arena(name.c_str(), "_UseIntro")) {}

int32_t Arena::index_of(const StringId& name) const {
    for (size_t i = 0; i < m_groups.size(); ++i)
        if (const CSpawnGroupComponent* const its = m_groups[i].get(); its && its->entity->name == name) return static_cast<int32_t>(i);
    return static_cast<int32_t>(m_groups.size()) - 1;
}

CSpawnGroupComponent* Arena::group(const StringId& name) const {
    const auto its = std::ranges::find_if(m_groups, [&name](const Group& each) { return each && each->entity->name == name; });
    return its == m_groups.end() ? nullptr : its->get();
}

void Arena::begin() {
    m_all_dead = false;
    g_game->m_board.get(section_of_level(), m_kept_all_dead, &m_all_dead);
    if (m_all_dead) return;
    String was;
    if (!g_game->m_board.get(section_of_level(), m_kept_selected, &was)) return select_another();
    if (CSpawnGroupComponent* const its = group(StringId(was.c_str()))) select(its);
}

// Of two always the other. Of more any other, but the one that it was in before is chosen by a chance of its own.
uint32_t Arena::choose() const {
    const size_t count = m_groups.size();
    const CSpawnGroupComponent* const now = m_selected.get();
    const int32_t at = now ? index_of(now->entity->name) : -1;
    if (at < 0) return *m_default.c_str() ? static_cast<uint32_t>(index_of(m_default)) : static_cast<uint32_t>(any_of(count));
    if (count < 3) return static_cast<uint32_t>(1 - at);
    String previous;
    if (!g_game->m_board.get(section_of_level(), m_kept_previous, &previous)) return static_cast<uint32_t>(at + 1 + any_of(count - 1)) % static_cast<uint32_t>(count);
    const int32_t before = index_of(StringId(previous.c_str()));
    if (canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f) < CTunableArenaManager::s_tunable.select_previous_arena_probability) return static_cast<uint32_t>(before);
    int32_t left = any_of(count - 2);
    for (int32_t i = 0; i < static_cast<int32_t>(count); ++i)
        if (i != before && i != at && left-- == 0) return static_cast<uint32_t>(i);
    return 0;
}

void Arena::select_another() {
    const uint32_t next = choose();
    Blackboard& board = g_game->m_board;
    const uint32_t level = section_of_level();
    board.set(level, m_kept_intro, board.has_value(level, m_kept_intro));   // so the first time it doesn't
    if (String now; board.get(level, m_kept_selected, &now)) board.set(level, m_kept_previous, now);
    select(next < m_groups.size() ? m_groups[next].get() : nullptr);        // FIX (A): of one alone the original takes a second that isn't there, and adds an empty one to the list
}

void Arena::select(CSpawnGroupComponent* next) {
    CSpawnGroupComponent* const old = m_selected.get();
    if (old) old->stop();
    m_selected = Group(next);
    if (old) forget_place(*old), look_for_metroids(true);
    if (next) {
        for (const Group& each : m_groups)
            if (each) turn_trigger(*each.get(), false);
        for (CSpawnPointComponent* const point : next->m_points) point->entity->turn(false);
        bool with_intro = false;
        g_game->m_board.get(section_of_level(), m_kept_intro, &with_intro);
        const auto its = std::ranges::find_if(next->m_points, [with_intro](const CSpawnPointComponent* point) { return (std::strstr(point->entity->name.c_str(), "Intro") != nullptr) == with_intro; });
        if (its != next->m_points.end()) (*its)->entity->turn(true);
        if (with_intro) turn_trigger(*next, true);
        else next->begin();
    }
    g_game->m_board.set(section_of_level(), m_kept_selected, String(next ? next->entity->name.c_str() : ""));
}

// --- the scenario's ---

Arena* Arenas::find(const StringId& name) {
    const auto its = std::ranges::find(m_all, name, &Arena::m_name);
    return its == m_all.end() ? nullptr : &*its;
}

void Arenas::add(CSpawnGroupComponent& group) {
    const StringId name(group.arena());
    if (!*name.c_str()) return;
    Arena* its = find(name);
    if (!its) its = &m_all.emplace_back(name);
    if (std::ranges::none_of(its->m_groups, [&group](const Arena::Group& each) { return each.get() == &group; })) its->m_groups.emplace_back(&group);
}

void Arenas::remove(CSpawnGroupComponent& group) {
    if (Arena* const its = *group.arena() ? find(StringId(group.arena())) : nullptr) std::erase_if(its->m_groups, [&group](const Arena::Group& each) { return !each || each.get() == &group; });
}

void Arenas::begin() {
    for (Arena& each : m_all) each.begin();
}

void Arenas::last_died(const CSpawnGroupComponent& group) {
    Arena* const its = *group.arena() ? find(StringId(group.arena())) : nullptr;
    if (!its) return;                                // FIX (A): the original writes through null for a group of no Metroids
    its->m_all_dead = true;
    g_game->m_board.set(section_of_level(), its->m_kept_all_dead, true);
    if (CSpawnGroupComponent* const now = its->m_selected.get()) now->stop(), its->m_selected = {};
}

void Arenas::set_default(const StringId& arena, const StringId& group) {
    if (Arena* const its = find(arena)) its->m_default = group;
}

void Arenas::select(const StringId& arena, const StringId& group) {
    Arena* const its = find(arena);
    if (CSpawnGroupComponent* const next = its ? its->group(group) : nullptr) its->select(next);
}

void Arenas::select_another(const StringId& arena) {
    if (Arena* const its = find(arena)) its->select_another();
}

}  // namespace msr::game
