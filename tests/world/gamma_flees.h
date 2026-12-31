// A Gamma Metroid of Area 3 that flees from cave to cave, in the game itself: its three fights, and how one of them begins, how it flees and how it dies. What `gammas_flee_in_play` and `metroid_finder_in_play` share.
#pragma once
#include <algorithm>
#include <cstring>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/action_tags.h"
#include "game/world/projectile_movement.h"
#include "game/world/animation_component.h"
#include "game/world/arenas.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_valve.h"
#include "game/world/inventory_component.h"

namespace {

struct Fight {
    const char* level;
    const char* arena;
    const char* point;                               // what its points' names begin with
    int caves;
    Vector3 stands[3];                               // where she fights it, in each
    char first;                                      // the cave where it is first, 0: any
    const char* near;                                // where the checkpoint before it is prepared
    const char* between;                             // what happens in between: the save, a death, or leaving the level
    float most;                                      // its life
    Vector3 by;                                      // on her way in, for one put straight in the cave comes before the points that make it
};
constexpr Fight kFights[] = {{"s033_area3b", "Gamma_004", "Gamma_004", 3, {{-3800, -16700, 0}, {-4100, -18600, 0}, {1000, -18100, 0}}, 0, "TG_SetCheckpoint_Gamma_004", "save", 2500, {}},
                             {"s030_area3", "Gamma_005", "SP_Gamma_005", 3, {{17700, 14900, 0}, {18100, 13100, 0}, {13800, 15700, 0}}, 0, "TG_SetCheckpoint_Gamma_005", "death", 2000, {}},
                             {"s036_area3c", "Gamma_007", "SP_Gamma_007", 2, {{-1000, 2300, 0}, {5100, 2600, 0}, {}}, 'A', "TG_SetCheckpoint_001_Gamma_007", "leaves", 2000, {5100, 2600, 0}}};
const Fight* fight = &kFights[0];

struct Gamma {
    CEntity* own = nullptr;
    CGammaAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};

Gamma made_by(const std::string& point) {
    const CEntity* const its = thing(point.c_str());
    auto* const part = its ? dynamic_cast<CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    CEntity* const one = part ? part->m_last.get() : nullptr;
    return one ? Gamma{one, dynamic_cast<CGammaAIComponent*>(one->way(Way::kAI)), life_of(*one)} : Gamma{};
}
Gamma in(int cave, bool intro) { return made_by(std::string(fight->point) + (intro ? "_Intro_" : "_") + char('A' + cave)); }

StringId kept(const char* end) { return of_arena(fight->arena, end); }
int cave_now() {
    String its;
    g_game->m_board.get(section_of_level(), kept("_SG"), &its);
    const std::string name = its.c_str();
    return name.empty() ? -1 : name.back() - 'A';
}
int32_t fled() { int32_t its = 0; g_game->m_board.get(section_of_level(), kept("_ValveUsed"), &its); return its; }
[[maybe_unused]] float life_kept() { float its = -1; g_game->m_board.get(section_of_level(), kept("_Life"), &its); return its; }
bool flag(const char* end) { bool its = false; g_game->m_board.get(section_of_level(), kept(end), &its); return its; }

void has(const char* item, float count) { static_cast<CInventoryComponent*>(game_entities().m_first_player.get()->way(Way::kInventory))->set(StringId(item), count); }
std::string plays(const CEntity* who) {
    const auto* const its = who ? dynamic_cast<const CAnimationComponent*>(who->way(Way::kAnimation)) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}
float amount(const char* item) { return items_of_player()->amount(StringId(item)); }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }
void hurt(const Gamma& it, float to) {
    for (int left = 60; left > 0 && it.life->life() > to && !it.life->is_dead(); --left) {
        Hit hit;
        hit.m_damage = std::min(100.0f, it.life->life() - to + 1), hit.m_kinds = kMissile;
        hit.m_by = game_entities().m_player.get();
        hit.m_touched = dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("core"));
        it.life->hit(hit);
    }
}

[[maybe_unused]] CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }
std::string letter() { return std::string("_") + char('A' + cave_now()); }
CSpawnGroupComponent* group_now() { return dynamic_cast<CSpawnGroupComponent*>(thing(("SG_" + std::string(fight->arena) + letter()).c_str())->part(StringId("SPAWNGROUP"))); }
bool trigger_is_on(int cave) { return thing((std::string("TG_") + fight->arena + "_" + char('A' + cave)).c_str())->way(Way::kTrigger)->is_enabled; }
bool others_are_off() {
    for (int each = 0; each < fight->caves; ++each)
        if (each != cave_now() && trigger_is_on(each)) return false;
    return true;
}
Gamma now_there() { return in(cave_now(), false) ? in(cave_now(), false) : in(cave_now(), true); }
bool is_near(float one, float other) { return std::fabs(one - other) < 1; }
std::string picture(const std::string& what) { return std::string(fight->arena) + "_" + what; }
void to_trigger() { her().put_at(thing((std::string("TG_") + fight->arena + letter()).c_str())->place.place()); }
void to_stand() { stands_at(her(), fight->stands[cave_now()].x, fight->stands[cave_now()].y); }

[[maybe_unused]] bool begins(uint32_t since, float life, bool out_of_valve) {
    is_well();
    press({});
    if (since == 0) to_trigger();
    if (since == 40 && !out_of_valve) to_stand();
    const Gamma it = now_there();
    static uint32_t came = 0;
    if (since == 0) came = 0;
    if (!it) return false;
    if (!came) {
        came = since;
        check(out_of_valve == (in(cave_now(), true) && plays(it.own).starts_with("spawn3")), out_of_valve ? "it comes out of the valve" : "it comes");
    }
    if (out_of_valve && since - came == 25) save(picture("comes_out_" + std::to_string(fled())));
    if (since == came + 30) to_stand();
    if (!it.ai->m_fights || since < came + 120) return false;
    std::printf("  in cave %c, fled %d times, life %.0f\n", 'A' + cave_now(), fled(), double(it.life->life()));
    check(is_near(it.life->life(), life * it.life->most()), "it fights, with the life it should have");
    check(!flag("_UseIntro") && !trigger_is_on(cave_now()), "and the next time it doesn't come out of the valve");
    return true;
}

// Until it is gone from this cave.
[[maybe_unused]] bool flees(uint32_t since, float at, float kept_is) {
    static int32_t before = 0;
    static int was_in = 0;
    static uint32_t waits = 0;
    static float goes_on_at = 0;
    is_well();
    press({});
    const Gamma it = now_there();
    if (since == 0) {
        before = fled(), was_in = cave_now(), waits = 0;
        check(it.ai->m_valves.size() == 2 && !it.ai->m_wants_a_valve, "it knows two valves, and goes to none");
        hurt(it, it.life->most() * at);
    }
    if (fled() == before) {
        if (!it) return false;
        const bool goes_in = plays(it.own) == "usevalve" || plays(it.own) == "frozenusevalve";
        if (!goes_in) return waits = 0, false;
        if (!waits) waits = since, check(it.ai->valve() && plays(it.ai->valve()) == "use", "it goes into the valve, which opens");
        const CAnimationComponent* const animation = animation_of(*it.own);
        if (since == waits + 30) save(picture("goes_in_" + std::to_string(before)));
        if (since == waits + 60) goes_on_at = animation->seconds_in("FullBody");
        if (since == waits + 90 && animation->seconds_in("FullBody") == goes_on_at) {
            if (is_partly_on_screen(*it.own)) check(false, "it waits though it is seen");
            const float valve = it.ai->valve()->place.place().x;
            stands_at(her(), valve + (it.at().x > valve ? 700.0f : -700.0f), it.at().y + 100);
        }
        return false;
    }
    if (it) return false;
    std::printf("  it is now in cave %c\n", 'A' + cave_now());
    check(fled() == before + 1 && cave_now() != was_in && !in(was_in, false) && !in(was_in, true), "it is gone from here, and in another cave");
    std::printf("  life kept %.0f\n", double(life_kept()));
    check(is_near(life_kept(), kept_is), "its life is kept");
    check(flag("_UseIntro") && trigger_is_on(cave_now()) && others_are_off() && !group_now()->m_on, "there it waits for her to step in, and only there");
    return true;
}

[[maybe_unused]] bool stays_and_dies(uint32_t since) {
    static int32_t before = 0;
    is_well();
    press({});
    const Gamma it = now_there();
    if (since == 0) check(it.ai->m_valves.empty(), "the third time it knows no valve"), hurt(it, it.life->most() * 0.1f), before = int32_t(amount("ITEM_METROID_COUNT"));
    if (since == 200) check(it && !it.ai->m_wants_a_valve && fled() == 2, "a tenth of its life is left, and it stays");
    if (since == 200 || (since > 200 && since % 30 == 0 && it && !it.life->is_dead())) hurt(it, 0);
    if (!flag("_AllDead") || amount("ITEM_METROID_COUNT") == float(before)) return false;
    check(int32_t(amount("ITEM_METROID_COUNT")) == before + 1 && amount("ITEM_ADN") == 1, "it dies, she has its DNA, and it is counted");
    check(!group_now()->m_on && others_are_off(), "and none of its caves makes another");
    return true;
}

[[maybe_unused]] void goes_to(const char* level, const char* start) {
    g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String(""));
}
[[maybe_unused]] bool is_in(const char* level) { return std::string(g_game->m_scenario.c_str()) == level && game_entities().m_player.get(); }

size_t drawn = 0;                                    // of the game's own pictures, since the step before

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(fight->level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    drawn = keeper.told.size();
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    if (frame - began >= part.most) {
        check(false, std::string(part.name) + ": it takes too long");
        now = parts.size();
        return;
    }
    if (!part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace
