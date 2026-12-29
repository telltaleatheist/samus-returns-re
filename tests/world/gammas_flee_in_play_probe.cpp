// The game itself, without a window, with a Gamma Metroid of Area 3 that flees from cave to cave: "4", "5" or "7". It comes in one of its caves, and as it has lost two fifths of its life it goes to a valve. While nobody sees it there it waits; then it is in, and gone from
// this cave. Where it is next it comes out of a valve as she steps in, as hurt as it was. At three tenths it flees once more, and the third time it stays, dies, and is gone for good.
// In between: "4", the game is saved and goes on from its files; "5", she dies in the second fight; "7", she leaves the level in the middle of it and comes back.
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

CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }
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

bool begins(uint32_t since, float life, bool out_of_valve) {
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
bool flees(uint32_t since, float at, float kept_is) {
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

bool stays_and_dies(uint32_t since) {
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

void goes_to(const char* level, const char* start) {
    g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String(""));
}
bool is_in(const char* level) { return std::string(g_game->m_scenario.c_str()) == level && game_entities().m_player.get(); }

int cave_before = -1;
const Part kParts[] = {
    {"it comes", 900, [](uint32_t since) {
        if (since == 0) {
            for (const char* const each : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB", "ITEM_VARIA_SUIT"}) has(each, 1);
            check(cave_now() >= 0 && (!fight->first || cave_now() == fight->first - 'A') && fled() == 0 && others_are_off(), "it is in one of its caves");
            her().put_at(thing(fight->near)->place.place());
        }
        if (since == 60 && fight->by.x != 0) stands_at(her(), fight->by.x, fight->by.y);
        if (since < 120) return false;
        if (since == 120) cave_before = cave_now();
        return begins(since - 120, 1, false);
    }},
    {"it flees", 1500, [](uint32_t since) { return flees(since, 0.55f, fight->most * 0.6f); }},
    {"in between", 1500, [](uint32_t since) {
        if (*fight->between != 's') return true;
        static int then = 0;
        is_well();
        if (since == 0) then = cave_now(), check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}) && g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the game is saved, and goes on from its files");
        if (since < 200) return false;
        check(cave_now() == then && fled() == 1 && is_near(life_kept(), fight->most * 0.6f) && flag("_UseIntro") && trigger_is_on(then) && others_are_off() && !group_now()->m_on, "it is where it was, as hurt as before, and waits for her to step in");
        return true;
    }},
    {"it is found again", 900, [](uint32_t since) { return begins(since, 0.6f, true); }},
    {"she dies", 1500, [](uint32_t since) {
        if (*fight->between != 'd') return true;
        CLifeComponent& life = *life_of(her());
        if (since == 0) hurt(now_there(), 900), life.die(true, false);
        if (since < 60 || life.is_dead()) {
            if (since > 30 && play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
            return false;
        }
        static uint32_t back = 0;
        if (!back) back = since;
        if (since < back + 100) return false;
        std::printf("  she is at %.0f %.0f; cave %c, fled %d, life kept %.0f\n", double(here().x), double(here().y), 'A' + cave_now(), fled(), double(life_kept()));
        check(cave_now() == cave_before && fled() == 0 && life_kept() == -1 && !flag("_UseIntro"), "she is back before the first fight, and so is it");
        return true;
    }},
    // In cave C she starts inside of the group's area, where the level hasn't its files yet: nothing comes until she was away once, as in the original. docs/arenas.md
    {"it comes anew", 1500, [](uint32_t since) {
        if (*fight->between != 'd') return true;
        static bool starts_inside = false;
        if (since == 0) starts_inside = group_now()->m_player_inside, std::printf("  she starts %s of its area\n", starts_inside ? "inside" : "outside");
        if (!starts_inside) return begins(since, 1, false);
        is_well();
        press({});
        if (since == 0) to_stand();
        if (since == 150 && now_there()) check(false, "it is there though she started inside of its area");
        if (since == 150) her().put_at(thing(fight->near)->place.place());
        return since >= 300 && begins(since - 300, 1, false);
    }},
    {"it flees anew", 1500, [](uint32_t since) { return *fight->between != 'd' || flees(since, 0.55f, fight->most * 0.6f); }},
    {"it is found once more", 900, [](uint32_t since) { return *fight->between != 'd' || begins(since, 0.6f, true); }},
    {"she leaves the level", 2500, [](uint32_t since) {
        if (*fight->between != 'l') return true;
        static uint32_t back = 0;
        static int then = 0;
        if (since == 0) then = cave_now(), hurt(now_there(), 900), goes_to("s030_area3", "StartPoint0");
        if (!is_in(fight->level) && !back && since > 30) { if (since > 300) back = since, goes_to(fight->level, "StartPoint0"); return false; }
        if (!back || !is_in(fight->level) || since < back + 200) return false;
        std::printf("  cave %c, fled %d, life kept %.0f, out of the valve %d\n", 'A' + cave_now(), fled(), double(life_kept()), flag("_UseIntro"));
        check(cave_now() == then && fled() == 1 && !flag("_UseIntro"), "it is still in that cave");
        return true;
    }},
    {"it is there", 900, [](uint32_t since) { return *fight->between != 'l' || begins(since, 0.6f, false); }},
    {"it flees again", 1500, [](uint32_t since) { return flees(since, 0.28f, fight->most * 0.3f); }},
    {"it is found the third time", 900, [](uint32_t since) { return begins(since, 0.3f, true); }},
    {"it stays", 1500, [](uint32_t since) { return stays_and_dies(since); }},
    {"it is gone", 1200, [](uint32_t since) {
        if (since == 0) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}) && g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the game is saved, and goes on from its files");
        if (since < 200) return false;
        const int cave = int((since - 200) / 60);
        is_well();
        if (cave == fight->caves) return check(flag("_AllDead"), "nothing of it is in any of its caves"), true;
        if ((since - 200) % 60 == 0) her().put_at(thing((std::string("TG_") + fight->arena + "_" + char('A' + cave)).c_str())->place.place());
        if ((since - 200) % 60 == 50 && (in(cave, false) || in(cave, true))) check(false, "it is dead, but there again");
        return false;
    }},
};
const std::span<const Part> parts = kParts;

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

int main(int count, char** arguments) {
    if (count > 1)
        for (const Fight& each : kFights)
            if (std::strchr(each.arena, arguments[1][0])) fight = &each;
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(10000, fight == &kFights[0] ? 29 : fight == &kFights[1] ? 39 : 31);
}
