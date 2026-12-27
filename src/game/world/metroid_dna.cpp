#include "game/world/metroid_dna.h"

#include <string>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/ai_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

namespace {

// Named after the group: SG_Name has ST_Name_Checkpoint. Empty when the level has none, so the nearest is taken.
std::string start_point_after(const CEntity& creature) {
    const CSpawnPointComponent* const point = point_of(creature);
    const std::string group = point && point->spawn_group() ? point->group() : "";
    const size_t line = group.find('_');
    if (line == std::string::npos) return "";
    const std::string name = "ST" + group.substr(line) + "_Checkpoint";
    return game_entities().find(StringId(name.c_str()), EntityLists::kAsScripts) ? name : "";
}

}  // namespace

void leave_dna(const CEntity& creature) {
    static const StringId kDefeated("DEFEATED_ENEMIES");
    log_once("Metroid DNA doesn't fly to Samus yet: she has it at once");
    const auto* const ai = dynamic_cast<const CAIComponent*>(creature.way(Way::kAI));
    CLifeComponent* const life = life_of(creature);
    if (ai && life && !ai->m_tells_point) life->tell_point();
    if (!g_game) return;
    if (const CCharClassAIComponent* const its = ai ? ai->own() : nullptr; its && !its->m_defeated_class.empty()) {
        int32_t count = 0;
        g_game->m_board.get(kDefeated.hash(), its->m_defeated_class, &count);
        g_game->m_board.set(kDefeated.hash(), its->m_defeated_class, count + 1);
    }
    g_game->keep(String("AfterADNScan"), String(start_point_after(creature).c_str()), {});
}

}  // namespace msr::game
