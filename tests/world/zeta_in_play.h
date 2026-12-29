// The game itself with the first Zeta Metroid of Area 4, without a window: what the tests of it share.
#pragma once
#include "by_keys.h"

#include "game/world/ai_attack_component.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_movement.h"

namespace {

using Door = CDoorLifeComponent::State;

struct Zeta {
    CEntity* own = nullptr;
    CZetaAIComponent* ai = nullptr;
    CZetaMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && moves && life; }
    Vector3 at() const { return own->place.place(); }
};

Zeta zeta() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId("SP_Zeta_001") || each->entity->name == StringId("Zeta_001"))
                if (CEntity* const one = each->m_last.get()) return {one, dynamic_cast<CZetaAIComponent*>(one->way(Way::kAI)), dynamic_cast<CZetaMovement*>(one->way(Way::kMovement)), life_of(*one)};
    return {};
}

// So a test can look at what it does without an attack.
[[maybe_unused]] void keep_from_attacks(const Zeta& it) {
    if (auto* const part = dynamic_cast<CAIAttackComponent*>(it.own->way(Way::kAIAttack))) part->mD8 = 1000;
}

[[maybe_unused]] bool its_door_is(Door state) {
    const CEntity* const door = thing("Door009");
    const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
    return life && life->state() == state;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s050_area5"), String("ST_SG_Zeta_001"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace
