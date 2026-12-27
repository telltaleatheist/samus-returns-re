#include "game/world/all_ai.h"

#include <algorithm>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/attack_turns.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {
namespace {

void turn_ai(bool on, std::initializer_list<StringId> but) {
    g_game->m_ai_is_on = on;
    for (CEntity* const each : game_entities().m_stepped.m_entities) {
        const CComponent* const model = each->way(Way::kModelUpdater);
        if (model && !model->enabled()) continue;
        if (std::ranges::find(but, each->name) != but.end()) continue;
        if (CComponent* const ai = each->way(Way::kAI)) ai->enable(on);
    }
    attack_turns().choose();
}

}  // namespace

void turn_ai_off(std::initializer_list<StringId> but) { turn_ai(false, but); }
void turn_ai_on() { turn_ai(true, {}); }

}  // namespace msr::game
