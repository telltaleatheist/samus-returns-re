// The game itself with the first Gamma Metroid of Area 2, without a window: what `gamma_in_play` and `gamma_attacks_in_play` share.
#pragma once
#include "by_keys.h"

#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"

namespace { uint64_t now_ns = 0; }
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

using Door = CDoorLifeComponent::State;

struct Gamma {
    CEntity* own = nullptr;
    CGammaAIComponent* ai = nullptr;
    CGammaMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && moves && life; }
    Vector3 at() const { return own->place.place(); }
};

Gamma gamma() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId("SP_Gamma_001"))
                if (CEntity* const one = each->m_last.get()) return {one, dynamic_cast<CGammaAIComponent*>(one->way(Way::kAI)), dynamic_cast<CGammaMovement*>(one->way(Way::kMovement)), life_of(*one)};
    return {};
}

[[maybe_unused]] bool doors_are(Door state) {
    for (const char* const each : {"Door010", "Door018"}) {
        const CEntity* const door = thing(each);
        const auto* const life = door ? dynamic_cast<const CDoorLifeComponent*>(door->way(Way::kLife)) : nullptr;
        if (!life || life->state() != state) return false;
    }
    return true;
}

// She goes to where it is, and the fight begins.
bool goes_to_it(uint32_t since) {
    if (since == 0) stands_at(her(), -6027, -4300);  // TG_SetCheckpoint_001_Gamma_001
    if (since == 60) stands_at(her(), -5300, -4400);
    const Gamma it = gamma();
    return since >= 90 && it && it.ai->m_fights;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s025_area2b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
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

