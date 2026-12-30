// The Baby Metroid in the game itself, for the tests that play with it: where it is, and a game that begins in Area 10 as if the Queen were dead. The program's argument is what the random numbers begin with.
#pragma once
#include "by_keys.h"

#include "crt/random.h"
#include "game/world/animation_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/inventory_component.h"
#include "game/world/nav_mesh.h"

namespace {

const char *const kLevel = "s100_area10", *const kNext = "s110_surfaceb";
const std::vector<SDL_Scancode> kNone;
uint32_t first_number = 1;

CEntity* baby() {
    static const StringId kPart("BABYHATCHLINGCREATION");
    const auto* const its = dynamic_cast<const CBabyHatchlingCreationComponent*>(her().part(kPart));
    return its ? its->m_baby.get() : nullptr;
}
bool is_there() { return baby() && baby()->on && baby()->in_play(); }
Vector2 at() { return {baby()->place.place().x, baby()->place.place().y}; }
CBabyHatchlingAIComponent& ai() { return *baby_ai_of(baby()); }
float from_goal() { return std::hypot(at().x - ai().m_goal.x, at().y - ai().m_goal.y); }
float from_her() { return std::hypot(at().x - here().x, at().y - here().y); }
bool is_at_her_side() { return is_there() && ai().m_has_goal && from_goal() < 60 && from_her() < 250; }
// And in no wall. It cuts a corner by a little.
bool is_in_room() {
    for (const Vector2& off : {Vector2{0, 0}, {40, 0}, {-40, 0}, {0, 40}, {0, -40}})
        if (g_nav_mesh && g_nav_mesh->polygon_at({at().x + off.x, at().y + off.y}, true) != NavMesh::kNowhere) return true;
    return false;
}
std::string plays(const CEntity& one) {
    const Action* const action = animation_of(one) ? animation_of(one)->action_in("FullBody") : nullptr;
    return action ? action->name.c_str() : "";
}
float has_it() { return dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->amount(StringId("ITEM_BABY_HATCHLING")); }
bool is_in(const char* level) { return g_game->m_scenario == StringId(level) && !g_game->m_scenario_is_loading && game_entities().m_player.get(); }

void tells(const char* what) {
    std::printf("  %s: she %.0f %.0f %s", what, double(here().x), double(here().y), plays(her()).c_str());
    if (baby()) std::printf(", the Baby %s %.0f %.0f %s, %.0f from its goal", is_there() ? "at" : "is away, at", double(at().x), double(at().y), plays(*baby()).c_str(), double(from_goal()));
    std::printf("\n");
}

void begins_with(Blackboard& board);                 // the test's own: what she has besides
extern const int kChecks;                            // and how many things it checks

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        crt::seed_random(first_number);
        game.m_board.set(StringId("DEFEATED_ENEMIES").hash(), StringId("Metroid"), 10);
        begins_with(game.m_board);
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(kLevel), String("ST_Queen_001_Checkpoint"), StringId("samus"), 0, String(""), String(""));   // as if the Queen were dead
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (!game_entities().m_player.get()) {
        if (late) check(false, std::string(part.name) + ": nobody plays"), now = parts.size();
        return;
    }
    life_of(her())->set_life(life_of(her())->most(), false);
    if (late) check(false, std::string(part.name) + ": it takes too long"), tells("late");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    now = std::min(now + 1, parts.size()), began = frame + 1;
}

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);                // of the first Metroid's
    return play(12000, kChecks);
}
