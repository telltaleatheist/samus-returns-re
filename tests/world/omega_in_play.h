// What the tests of the Omega Metroid of Area 7 in play share: the Omega, hits at it, and the way to it. Samus opens the area's first seal, as after the Zeta, shoots the Omega's door open and walks in.
// Each has the parts that it goes through in `parts`, and `first_number`, with which the random numbers begin, moves when she comes.
#pragma once
#include "by_keys.h"

#include <cstring>

#include "crt/random.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/cutscene.h"
#include "game/world/hazardous_pool.h"
#include "game/world/inventory_component.h"
#include "game/world/omega_ai.h"

namespace {

uint32_t first_number = 0;

struct Omega {
    CEntity* own = nullptr;
    COmegaAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

Omega omega() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<COmegaAIComponent*>(one->way(Way::kAI))) return {one, ai, life_of(*one)};
    return {};
}

[[maybe_unused]] float amount(const char* item) { return items_of_player()->amount(StringId(item)); }

// What a hit of 100 takes from its life, and from its shell's.
struct Took {
    float life = 0, shell = 0;
    HitResult result{};
};
[[maybe_unused]] Took hits(const Omega& it, uint32_t kinds, const char* part, float damage = 100) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds;
    hit.m_by = game_entities().m_player.get();
    hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId(part));
    if (!hit.m_touched) check(false, std::string("it has a ") + part);
    const float life = it.life->life(), shell = it.ai->m_shell_life;
    const HitResult result = it.life->hit(hit);
    return {life - it.life->life(), shell - it.ai->m_shell_life, result};
}

[[maybe_unused]] const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool is(const char* one, const char* other) { return std::strcmp(one, other) == 0; }

// So a test can look at what it does without an attack.
[[maybe_unused]] void keep_from_attacks(const Omega& it, bool on) { dynamic_cast<CAIAttackComponent&>(*it.own->way(Way::kAIAttack)).mD8 = on ? 1000.0f : 0.0f; }

[[maybe_unused]] void stays(const Omega& it) { it.ai->m_ignored_for_time = true, it.ai->m_ignored_for = 1; }

bool drained(const char* pool) {
    const CEntity* const its = thing(pool);
    const auto* const acid = its ? dynamic_cast<const CHazarousPoolComponent*>(its->part(StringId("HAZAROUSPOOL"))) : nullptr;
    return acid && acid->m_is_drained;
}

bool opens_first_seal(uint32_t since) {
    if (since == 0) {
        crt::seed_random(first_number);
        for (const auto& [item, how_many] : std::initializer_list<std::pair<const char*, float>>{{"ITEM_ADN", 1.0f}, {"ITEM_WEAPON_MISSILE_MAX", 200.0f}, {"ITEM_WEAPON_MISSILE_CURRENT", 200.0f}, {"ITEM_WEAPON_WAVE_BEAM", 1.0f}, {"ITEM_WEAPON_PLASMA_BEAM", 1.0f}})
            dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId(item), how_many);
    }
    press(since > 40 && here().x < -250 && !is_ignored() ? std::vector{kRight} : std::vector<SDL_Scancode>{});
    if (since < 100 || !drained("LE_HazarousPool_001") || is_ignored()) return false;
    check(amount("ITEM_ADN") == 0 && !drained("LE_HazarousPool_002"), "the Zeta's DNA opens the first seal, and the Omega's room becomes another one");
    stands_at(her(), 2450, 7650);
    return true;
}

bool comes_in(uint32_t since) {
    if (since < 23 * first_number) return press({}), false;   // so that all comes at another moment
    since -= 23 * first_number;
    press(since < 30 ? std::vector<SDL_Scancode>{} : since < 33 ? std::vector{kLeft} : since > 45 && since < 48 ? std::vector{kFires} : since < 110 ? std::vector<SDL_Scancode>{} : std::vector{kLeft});
    if (!g_cutscenes.plays()) return false;
    press({});
    check(here().x < 1000 && omega(), "she comes through the door, and the scene begins");
    return true;
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.m_board.set(StringId("GAME").hash(), StringId("DNAMechIntroDone"), true);   // the seal of the first area did it
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s070_area7"), String("ST_ChozoUnlockAreaDNA_Checkpoint_001"), StringId("samus"), 0, String(""), String(""));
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
