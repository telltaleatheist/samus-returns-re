// What follows the death of the Diggernaut of Area 7: its last scene, the wreck in the wall, and the Power Bomb that blows it away. docs/diggernaut.md, "Its end"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/action_tags.h"
#include "game/world/aerial_ramming.h"
#include "game/world/animation_component.h"
#include "game/world/collision_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_wall.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/player_change.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"

namespace msr::game {

namespace {

const StringId kDead("manicMinerDead"), kDisassembled("manicMinerDisassembled"), kArm("manicminerarm"), kFalls("collisionfall");

CEntity* wall() {
    static const StringId kWall("LE_ManicMinerWall");
    return game_entities().find(kWall, EntityLists::kAsScripts);
}

bool is_kept(const StringId& name) {
    bool is = false;
    return g_game->m_board.get(section_of_level(), name, &is) && is;
}

void ignore_buttons(bool on) {
    const CEntity* const her = game_entities().m_player.get();
    if (auto* const input = her ? static_cast<CInputComponent*>(her->way(Way::kInput)) : nullptr) input->ignore_all(on, on);
}

}  // namespace

// She stands at a place of the level, as herself.
void CManicMinerBotAIComponent::place_her_after_scene() const {
    EntityLists& lists = game_entities();
    CEntity* const her = lists.m_player.get();
    if (!her || !(her->group || lists.m_scenario)) return;
    if (her->way(Way::kMorphBallMovement)) ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(), false);
    CEntity* const now = lists.m_player.get();
    const LevelPoint* const there = point_of_level("LM_ManicMinerBotDeath");
    if (!now || !there) return;                      // FIX (A): the original reads through null
    now->face(there->angles);
    now->put_at(there->at);
    start_action(*now, "relaxshot", kAgain);
}

void CManicMinerBotAIComponent::wreck_comes() {
    static const StringId kController("WALLCONTROLLER");
    CEntity* const its = wall();
    if (!its) return;
    if (auto* const controller = dynamic_cast<CManicMinerWallControllerComponent*>(its->part(kController))) controller->m_machine = EntityHandle(entity);
    start_action(*its, "demolish");
    if (auto* const colliders = static_cast<CCollisionComponent*>(its->way(Way::kCollision))) colliders->add_layers(kArm, kGeneric | kHittableEnemy);
}

void CManicMinerBotAIComponent::death_happened(int16_t kind) {
    if (kind == 141) {
        g_game->m_board.set(section_of_level(), kDead, true);
        ignore_buttons(true);
    } else if (kind == 190) {
        ignore_buttons(false);
    } else if (kind == 191) {
        place_her_after_scene();
    } else if (kind == 189) {
        CEntity* const item = m_power_bomb.get();
        if (!item) return;
        item->turn(true);
        if (start_action(*item, "spawn")) item->way(Way::kAnimation)->step(0);
    } else if (kind == 225) {
        wreck_comes();
    } else if (kind == 243) {                        // of "disassembling": nothing is left of it
        CEntity* const its = wall();
        if (auto* const colliders = its ? static_cast<CCollisionComponent*>(its->way(Way::kCollision)) : nullptr) {
            colliders->take_layers(kArm, kGeneric | kHittableEnemy);
            colliders->remove(kFalls);
        }
        game_entities().m_boss = EntityHandle();
    }
}

void CManicMinerBotAIComponent::dead_scene_ends() {
    wreck_comes();
    if (const CEntity* const her = game_entities().m_player.get())
        if (CLifeComponent* const life = life_of(*her)) life->m_only_reacts = false;
    if (CLifeComponent* const life = life_of(*entity)) life->m_state = CLifeComponent::State::kDead;
}

void CManicMinerBotAIComponent::falls_apart() {
    static const StringId kShakes("MANIC_MINER_BOT_DISASSEMBLY");
    start_action(*entity, "disassembling");
    shake(kShakes, {0, 1, 0});
    if (const CEntity* const its = wall()) start_action(*its, "disassembly");
    g_game->m_board.set(section_of_level(), kDisassembled, true);
}

void CManicMinerWallControllerComponent::entered(ScenarioEntities&) {
    if (is_kept(kDisassembled)) {
        start_action(*entity, "disassembly", kAgain);
        CAnimationComponent* const plays = animation_of(*entity);
        if (const Action* const action = plays ? plays->action_in("FullBody") : nullptr) plays->set_time(action->seconds, false);
        if (auto* const colliders = static_cast<CCollisionComponent*>(entity->way(Way::kCollision))) colliders->take_layers(kFalls, kGeneric);
    } else if (is_kept(kDead)) {
        start_action(*entity, "demolish");
    }
}

}  // namespace msr::game
