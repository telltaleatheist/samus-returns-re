// The game itself, without a window, with a Gamma Metroid of Area 3 that flees from cave to cave: "4", "5" or "7". It comes in one of its caves, and as it has lost two fifths of its life it goes to a valve. While nobody sees it there it waits; then it is in, and gone from
// this cave. Where it is next it comes out of a valve as she steps in, as hurt as it was. At three tenths it flees once more, and the third time it stays, dies, and is gone for good.
// In between: "4", the game is saved and goes on from its files; "5", she dies in the second fight; "7", she leaves the level in the middle of it and comes back.
#include "gamma_flees.h"

namespace {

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

}  // namespace

int main(int count, char** arguments) {
    if (count > 1)
        for (const Fight& each : kFights)
            if (std::strchr(each.arena, arguments[1][0])) fight = &each;
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(10000, fight == &kFights[0] ? 29 : fight == &kFights[1] ? 39 : 31);
}
