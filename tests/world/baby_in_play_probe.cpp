// The game itself, without a window, with the Baby Metroid in Area 10. The scene in which it hatches plays as Samus runs into its room, and from its end on the Baby flies after her: it stays beside her, plays by itself while she stands,
// and finds its way to her around walls and through a door. Once time goes on as usual after Phase Drift it jumps to a place out of the picture. It is there after Continue, and in the next level.
// The argument is what the random numbers begin with, and moves where Samus stands.
#include "by_keys.h"

#include <cstring>
#include <set>

#include "crt/random.h"
#include "game/world/animation_component.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/baby_movement.h"
#include "game/world/cutscene.h"
#include "game/world/inventory_component.h"
#include "game/world/nav_mesh.h"
#include "game/world/nav_search.h"

namespace {

const char *const kLevel = "s100_area10", *const kNext = "s110_surfaceb";
const std::vector<SDL_Scancode> kNone;
constexpr float kDoor = -3650;                       // Door009's x
uint32_t first_number = 1;
float shift() { return 40 * float((first_number - 1) % 4); }   // farther to the left she stands on a lower ledge, where its way has no place out of the picture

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

// It comes to her, wherever it is; and never through a wall.
bool comes(uint32_t since, const char* what) {
    static bool all = true;
    static float farthest = 0;
    if (since == 0) all = true, farthest = 0;
    all = all && is_there() && is_in_room();
    farthest = std::max(farthest, from_her());
    if (since % 20 == 0) save(std::string(what) + "_" + std::to_string(1000 + since));
    if (since < 5 || !is_at_her_side()) return false;
    std::printf("  from %.0f away, in %u steps\n", double(farthest), since);
    tells(what);
    check(all, std::string(what) + ": it comes to her side, and never through a wall");
    return true;
}

std::set<std::string> played;
bool was_on_other_side = false;

const Part kParts[] = {
    {"into its room", 400, [](uint32_t since) {
        if (since == 0) check(baby() && !is_there() && has_it() == 0, "the Baby isn't there before its scene");
        press({kLeft});
        return g_cutscenes.plays();
    }},
    {"the scene", 2500, [](uint32_t since) {
        press(kNone);
        if (since == 0) check(std::strstr(g_cutscenes.take().m_name.c_str(), "metroidhatchlingintro") != nullptr, "its scene plays");
        if (since % 60 == 0) save("scene_" + std::to_string(1000 + since));
        if (g_cutscenes.plays()) return false;
        tells("over");
        check(since > 1200 && is_there() && has_it() == 1 && from_her() < 300, "after it the Baby is there, near her, and hers");
        return true;
    }},
    {"it comes", 300, [](uint32_t since) { return comes(since, "at first"); }},
    {"she stands", 4000, [](uint32_t since) {
        if (since == 0) played.clear(), was_on_other_side = false;
        played.insert(plays(*baby()));
        const float side = (at().x - here().x) * (her().place.angles().y > 0 ? 1.0f : -1.0f);
        was_on_other_side |= side > 60;
        if (since % 25 == 0 && since < 1500) save("plays_" + std::to_string(1000 + since));
        const auto some = [](const char* like) { return std::ranges::any_of(played, [like](const std::string& each) { return each.rfind(like, 0) == 0; }); };
        if (!some("relaxspecial") || !some("turn") || !was_on_other_side) return false;
        std::printf(" ");
        for (const std::string& each : played) std::printf(" %s", each.c_str());
        std::printf("\n");
        tells("plays");
        check(is_there() && from_her() < 400, "while she stands it plays, and flies to her other side");
        return true;
    }},
    {"she runs", 700, [](uint32_t since) {
        static float farthest = 0, fastest = 0;
        if (since == 0) farthest = fastest = 0;
        press({since < 150 ? kRight : kLeft});
        farthest = std::max(farthest, from_her());
        fastest = std::max(fastest, baby_movement_of(*baby())->real_speed_length);
        if (since % 25 == 0) save("runs_" + std::to_string(1000 + since));
        if (since < 300) return false;
        press(kNone);
        std::printf("  %.0f away at most, as fast as %.0f\n", double(farthest), double(fastest));
        check(farthest < 900 && fastest > 900, "it keeps up with her as she runs");
        return true;
    }},
    {"she stops", 300, [](uint32_t since) { return comes(since, "as she stops"); }},
    {"around walls", 900, [](uint32_t since) {
        if (since == 0) {
            stands_at(her(), -1700 - shift(), 12560);
            return false;
        }
        if (since == 3) {
            const std::vector<Vector2> way = find_way(*g_nav_mesh, baby_movement_of(*baby())->half_side(), at(), ai().m_goal, true);
            std::printf("  she is at %.0f %.0f, it at %.0f %.0f, and its way there has %zu places\n", double(here().x), double(here().y), double(at().x), double(at().y), way.size());
            check(way.size() > 3, "its way to her bends");
        }
        return since > 3 && comes(since - 4, "around walls");
    }},
    {"before a door", 300, [](uint32_t since) {
        if (since == 0) {
            stands_at(her(), kDoor - 160 - shift() / 4, 8150);
            baby()->put_at({here().x - 100, here().y + 60, 220});
        }
        return since > 60 && is_at_her_side();
    }},
    {"through it", 500, [](uint32_t since) {
        std::vector keys{kRight};
        if (since % 20 < 5) keys.push_back(kFires);
        press(keys);
        if (since % 20 == 0) save("door_" + std::to_string(1000 + since));
        if (here().x < kDoor + 400 && since < 499) return false;
        press(kNone);
        return true;
    }},
    {"it comes after", 400, [](uint32_t since) {
        if (!comes(since, "through the door")) return false;
        check(here().x > kDoor + 150 && at().x > kDoor, "both are on the other side of the door");
        return true;
    }},
    {"time is slow", 300, [](uint32_t since) {
        static Vector2 before{0, 0};
        static bool jumped = false;
        if (since == 0) {
            jumped = false;
            stands_at(her(), -1700 - shift(), 12560);
            baby()->put_at({-2995, 11400, 220});
        }
        g_time_speed = since < 30 ? 0.3f : 1.0f;     // as Phase Drift does it
        if (since >= 30 && !jumped && std::hypot(at().x - before.x, at().y - before.y) > 200) {
            jumped = true;
            tells("jumps");
            check(from_her() < 1500, "it jumps after her as time goes on as usual");
        }
        before = at();
        if (!is_at_her_side()) return false;
        check(jumped, "and is at her side soon");
        std::printf("  after %u steps\n", since);
        return true;
    }},
    {"a save", 100, [](uint32_t since) {
        if (since == 0) check(g_game->save(String("AProbe"), String("[MANTAIN]"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 900, [](uint32_t since) {
        if (since < 100 || !is_in(kLevel) || !comes(since, "after Continue")) return false;
        check(has_it() == 1, "it is hers still");
        return true;
    }},
    {"to the next level", 10, [](uint32_t) { return script::call("Game.LoadScenario", {"c10_samus", kNext, "StartPoint0", "", 1.0f}), true; }},
    {"there", 900, [](uint32_t since) { return since > 100 && is_in(kNext) && comes(since, "in the next level"); }},
    {"she runs there", 100, [](uint32_t since) { return press(since < 40 ? std::vector{kRight} : kNone), since > 40; }},
    {"it follows there", 400, [](uint32_t since) { return comes(since, "there as well"); }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        crt::seed_random(first_number);
        game.m_board.set(StringId("DEFEATED_ENEMIES").hash(), StringId("Metroid"), 10);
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
    return play(12000, 20);
}
