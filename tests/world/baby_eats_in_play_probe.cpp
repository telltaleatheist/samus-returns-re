// The game itself, without a window, with the Baby Metroid at walls of crystal. While Samus runs it eats nothing; as she stands it flies to the wall, eats one block after the other, and she runs through where the wall was, which is
// then part of the creatures' ways too. A death and Continue put the wall back, though the checkpoint and the save were made with it open. On the surface it eats the first wall as well.
// The argument is what the random numbers begin with, and moves where Samus stands.
#include "with_the_baby.h"

#include <cstring>
#include <set>

#include "game/world/blocks.h"
#include "game/world/cutscene.h"
#include "game/menus/ingame_menu.h"

namespace {

const char* const kStart = "ST_Queen_001_Checkpoint";
constexpr float kWall = -7000;                       // the first one's left side, beyond the Queen's room
float shift() { return 45 * float((first_number - 1) % 4); }

struct Wall {
    int stands = 0, broken = 0;
    std::vector<Vector2> middles;
};
// The blocks of crystal around a place, of a group that is on.
Wall wall_at(float x, float y) {
    Wall wall;
    if (g_level_blocks)
        for (const auto& group : g_level_blocks->m_groups)
            for (const Block& each : group->m_blocks) {
                const Vector2 middle = middle_of(each);
                if (!group->m_on || each.m_kind != BlockKind::kBaby || std::hypot(middle.x - x, middle.y - y) > 700) continue;
                ++(each.m_state == BlockState::kBroken ? wall.broken : wall.stands), wall.middles.push_back(middle);
            }
    return wall;
}
Wall first_wall() { return wall_at(kWall + 50, 11400); }
int open_ways(const Wall& wall) {
    int open = 0;
    for (const Vector2& each : wall.middles) open += g_nav_mesh->polygon_at(each, false) != NavMesh::kNowhere;
    return open;
}

bool is_whole() { const Wall wall = first_wall(); return wall.stands == 4 && open_ways(wall) == 0; }

// It eats all of what is around that place while she stands, but for as many blocks, which lie too far for the picture.
bool eats(uint32_t since, float x, float y, int left, const char* what) {
    static std::set<std::string> did;
    static int before = 0;
    static uint32_t at_once = 0;
    static size_t count = 0;
    const Wall wall = wall_at(x, y);
    if (since == 0) did.clear(), before = wall.broken, at_once = 0, count = wall.middles.size();
    press(kNone);
    did.insert(plays(*baby()));
    if (wall.broken > before + 1) at_once = since;
    before = wall.broken;
    if (since % 5 == 0) save(std::string(what) + "_" + std::to_string(1000 + since));
    if (wall.stands > left || since < 10) return false;
    std::printf("  %d of %zu blocks in %u steps;", wall.broken, count, since);
    for (const std::string& each : did) std::printf(" %s", each.c_str());
    std::printf("\n");
    check(count > 3 && !at_once, std::string(what) + ": it eats them one after the other");
    check(did.contains("eatruninit") && did.contains("eating"), "with its actions for that");
    check(open_ways(wall) == wall.broken, "and there the creatures' ways are open");
    return true;
}
bool runs_through(uint32_t since, float to) {
    press({kLeft});
    if (since % 10 == 0) save("through_" + std::to_string(1000 + since));
    if (here().x > to) return false;
    press(kNone);
    return true;
}
const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }

const Part kParts[] = {
    {"its scene", 2500, [](uint32_t since) {         // plays though it is hers already
        press(since < 200 && !g_cutscenes.plays() ? std::vector{kLeft} : kNone);
        if (since < 200 || g_cutscenes.plays() || !is_there()) return false;
        script::call("Game.SaveGame", {"checkpoint", "Checkpoint_AfterQueen", kStart, true});   // as the Queen's end does it
        return true;
    }},
    {"before the wall", 200, [](uint32_t since) {
        if (since == 0) stands_at(her(), -5200, 11330);
        return since > 30 && is_at_her_side();
    }},
    {"she runs", 200, [](uint32_t since) {
        static bool nothing = true;
        if (since == 0) check(is_whole(), "a wall of four blocks, through which no creature's way leads"), nothing = true;
        nothing = nothing && first_wall().broken == 0 && plays(*baby()).rfind("eat", 0) != 0;
        if (!runs_through(since, -6650 + shift())) return false;
        check(nothing, "while she runs it leaves the wall alone");
        return true;
    }},
    {"it eats", 400, [](uint32_t since) { return eats(since, kWall + 50, 11400, 0, "first wall"); }},
    {"she runs through", 200, [](uint32_t since) {
        if (!runs_through(since, kWall - 300)) return false;
        check(here().x < kWall - 250, "the way is open for her");
        script::call("Game.SaveGame", {"checkpoint", "Checkpoint_AfterQueen", kStart, true});
        check(g_game->save(String("AProbe"), String(kStart), true, {}) && first_wall().stands == 0, "a checkpoint and a save, with the wall open");
        return true;
    }},
    {"a death", 900, [](uint32_t since) {
        static uint32_t died = 0;
        if (since == 0) died = 0;
        if (since < 2) life_of(her())->set_life(1, false);
        if (since == 2) life_of(her())->die(true, true);
        if (!died && life_of(her())->is_dead()) died = since;
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            const_cast<CIngameMenu&>(menu()).on_activated(yes);
        }
        if (!died || life_of(her())->is_dead() || since < died + 170) return false;
        return check(std::fabs(here().x - 400) < 60 && is_there() && is_whole(), "after a death the wall is whole again, and the Baby there"), true;
    }},
    {"the save", 100, [](uint32_t since) {
        if (since == 0) stands_at(her(), -5200, 11330);
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "the game goes on from its files");
        return true;
    }},
    {"after Continue", 900, [](uint32_t since) {
        if (since < 100 || !is_in(kLevel) || !is_there()) return false;
        return check(std::fabs(here().x - 400) < 60 && is_whole(), "after Continue it is whole again"), true;
    }},
    {"to the surface", 10, [](uint32_t) { return script::call("Game.LoadScenario", {"c10_samus", kNext, "StartPoint0", "", 1.0f}), true; }},
    {"there", 900, [](uint32_t since) { return since > 100 && is_in(kNext) && is_there(); }},
    {"below a wall there", 200, [](uint32_t since) {
        if (since == 0) stands_at(her(), -38950 - shift() / 6, 1030);
        return since > 5 && std::fabs(here().y - 1030) < 60;
    }},
    {"it eats there", 400, [](uint32_t since) { return eats(since, -39150, 1250, 2, "on the surface"); }},
};
const std::span<const Part> parts = kParts;
const int kChecks = 14;
void begins_with(Blackboard& board) { board.set(String("PLAYER_INVENTORY").hash(), StringId("ITEM_BABY_HATCHLING"), 1.0f); }

}  // namespace
