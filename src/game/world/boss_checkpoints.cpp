#include "game/world/boss_checkpoints.h"

#include <algorithm>

#include "game/engine/game_steps.h"
#include "game/world/door_life.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

namespace {

constexpr const char* kStays = "[MANTAIN]";
using Kept = GameObject::Kept;

// FIX (A): no for no player, whom the original reads through null.
bool she_lives() {
    const CEntity* const player = game_entities().m_player.get();
    const CLifeComponent* const life = player ? life_of(*player) : nullptr;
    return life && !life->is_dead() && life->life() > 0;
}

CDoorLifeComponent* door_of(const EntityHandle& door) { return door.get() ? dynamic_cast<CDoorLifeComponent*>(life_of(*door.get())) : nullptr; }

// One that it made lives, or it has one still to make. A group that makes one after the other doesn't count.
bool has_any(const EntityHandle& which) {
    static const StringId kPart("SPAWNPOINT");
    const auto* const point = which.get() ? dynamic_cast<const CSpawnPointComponent*>(which.get()->part(kPart)) : nullptr;
    const CSpawnGroupComponent* const group = point ? point->spawn_group() : nullptr;
    if (!group || group->m_again) return false;
    const CEntity* const last = point->m_last.get();
    if (const CLifeComponent* const life = last ? life_of(*last) : nullptr; life && !life->is_dead()) return true;
    return point->m_count == 0 && group->entity->on && group->entity->in_play();
}

}  // namespace

BossCheckpoints& boss_checkpoints() {
    static BossCheckpoints its;
    return its;
}

void BossCheckpoints::keep(const char* key, const String& start_point, const GameObject::Keeping& how) { g_game->keep(String(key), start_point, how); }

void BossCheckpoints::near(const char* before, const char* after, const char* group, const char* second, const char* third) {
    if (!g_game || !she_lives()) return;
    m_before = String(before);
    m_after = String(after);
    g_game->kept(Kept::kFourth).clear();
    keep(kAfter, String(kStays), {.to = Kept::kFourth});
    if (!*m_after.c_str() || m_is_dead || !*m_boss.c_str()) return;
    if (m_boss == group || m_boss == second || m_boss == third) keep(kAfter, m_after, {.from = Kept::kFourth, .to = Kept::kCheckpoint});
}

void BossCheckpoints::fight_began(const StringId& group) {
    static const StringId kPlayer("PLAYER"), kStartPoint("StartPoint");
    if (!g_game || !she_lives()) return;
    m_boss = String(group.c_str());
    if (!*m_before.c_str()) return;
    g_game->kept(Kept::kFourth).set(kPlayer.hash(), kStartPoint, m_before);
    keep(kBefore, String(kStays), {.writes = false, .from = Kept::kFourth, .to = Kept::kCheckpoint});
}

void BossCheckpoints::boss_died() {
    m_before = m_after = m_boss = String("");
    m_is_dead = true;
}

void BossCheckpoints::arrived(const StringId& start_point) {
    forget_doors();
    if (m_after == start_point.c_str() || m_before == start_point.c_str()) {
        if (g_game) keep(kAfter, String(kStays), {.to = Kept::kFourth});
        return;
    }
    m_before = m_after = m_boss = String("");
    m_is_dead = false;
}

void BossCheckpoints::shut_doors(const std::vector<EntityHandle>& doors, const std::vector<EntityHandle>& points) {
    if (!m_points.empty()) return;
    open_doors();
    m_doors = doors;
    for (const EntityHandle& each : m_doors)
        if (CDoorLifeComponent* const door = door_of(each)) door->lock(false);
    m_points = points;
}

void BossCheckpoints::open_doors_if_all_died() {
    if (!m_points.empty() && std::ranges::none_of(m_points, has_any)) open_doors();
}

void BossCheckpoints::open_doors() {
    for (const EntityHandle& each : m_doors)
        if (CDoorLifeComponent* const door = door_of(each)) door->unlock();
    forget_doors();
}

void BossCheckpoints::forget_doors() {
    m_doors.clear();
    m_points.clear();
}

}  // namespace msr::game
