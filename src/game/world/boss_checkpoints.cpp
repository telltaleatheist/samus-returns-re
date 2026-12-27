#include "game/world/boss_checkpoints.h"

#include "game/engine/game_steps.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"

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
    if (m_after == start_point.c_str() || m_before == start_point.c_str()) {
        if (g_game) keep(kAfter, String(kStays), {.to = Kept::kFourth});
        return;
    }
    m_before = m_after = m_boss = String("");
    m_is_dead = false;
}

}  // namespace msr::game
