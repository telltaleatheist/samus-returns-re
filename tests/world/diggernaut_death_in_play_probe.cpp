// The game itself, without a window, with the end of the Diggernaut of Area 7. Samus loses to it once, and finds it whole. Then it is beaten: two pairs of the ring's contacts are gone, her last bomb takes the third, and its last scene plays.
// She breaks the sphere that it leaves, takes the Power Bomb and lays one: the wreck falls apart, the wall comes down, and she walks on through the door behind it.
// The argument is what the random numbers begin with, moves when she comes and when she lays a bomb, and says which arm goes first. With 2 the game is saved and gone on with from its files once the way is open, with the others while the wreck
// still hangs in the wall. Meanwhile it is written down which music plays.
#include "../audio/open_music.h"
#include "diggernaut_after_in_play.h"

namespace {

constexpr const char *kFightMusic = "m_boss_manic_miner_bot99", *kHallMusic = "t_matad_area01_damage", *kAfterMusic = "boss_go", *kOpenMusic = "t_matad_ambi06", *kHerEnd = "samusdeathstream";

bool goes_on_with_wreck() { return first_number != 2; }

// The game is saved, and goes on from its files. She is at the start point nearest to where she was then, as after an item that she takes.
bool goes_on(uint32_t since) {
    press(kNone);
    if (since == 0) check(g_game->save(String("AProbe"), String(""), true, {}), "the game is saved");
    if (since == 60) check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
    return since >= 320;
}

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"she loses", 900, [](uint32_t since) {
        static uint32_t died = 0;
        press(kNone);
        if (since == 0) life_of(her())->set_life(1, false), check(music_now() == kFightMusic, "the music is that of the fight alone");
        if (since == 30) {
            hits(machine(), kMissile, "head");
            Hit hit;
            hit.m_damage = 100, hit.m_by = machine().own;
            life_of(her())->hit(hit);
        }
        if (!died && life_of(her())->is_dead()) died = since;
        if (died && since == died + 20) check(music_now() == kHerEnd, "that of her end alone is heard then");
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        if (!died || life_of(her())->is_dead() || since < died + 170) return false;
        std::printf("  she dies after %u steps, and goes on at %.0f %.0f\n", died, double(here().x), double(here().y));
        check(here().x > -17900 && !machine() && deaths() == 0 && !is_kept("manicMinerDead"), "it can beat her, and she goes on before its door");
        check(is_heard(kHallMusic), "to the music of that hall");
        return true;
    }},
    kToItsDoor,
    kItComes,
    {"the fight begins again", 120, [](uint32_t since) {
        const Machine it = machine();
        if (since == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_SPIDER_BALL", 1.0f});
        it.ai->m_no_attacks = true;
        if (!it.ai->m_fights || !fight_camera()) return false;
        check(it.life->life() == it.life->most() && it.ai->m_preset == 0 && !it.ai->m_lost_left && !it.ai->m_lost_right && it.ai->m_ring.m_big.m_there[0], "it is whole");
        check(music_now() == kFightMusic, "with the music of the fight");
        check(wall_plays() == "relax" && !is_on(kSphere) && !is_on(kDoor), "the wall stands, and neither the Power Bomb nor the door behind it is there");
        return true;
    }},
    {"it is stunned", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "death_stunned_1"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 600, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "death_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"the last contacts", 4000, [](uint32_t since) {
        const Machine it = machine();
        if (since == 0) {
            keeps_her_well(), stands_at(her(), it.at().x + 700, kGround), hits(it, kMissile, "head", 1e5f);
            for (int i = 0; i < 2; ++i) it.ai->m_ring.m_small.m_there[i] = it.ai->m_ring.m_big.m_there[i] = false;
        }
        if (it.life->is_dead()) {
            press(kNone);
            std::printf("  it dies after %u steps\n", since);
            check(left_of(it.ai->m_ring.m_big) == 0 && deaths() == 1, "her bomb takes the last contact, and it dies");
            return true;
        }
        if (it.ai->is_stunned() && it.ai->m_ring.m_camera_began && its_camera()) bombs_at_ring(it, since, 0);
        else press(kNone);
        if (!it.ai->is_stunned() && begins(plays(*it.own), "relax") && since > 300) hits(it, kMissile, "head", 1e5f);
        return false;
    }},
    kItsLastScene,
    {"what is heard after it", 10, [](uint32_t) { return check(music_now() == kAfterMusic, "the room has another music now that it is beaten"), true; }},
    kTakesPowerBomb,
    {"goes on with the wreck there", 400, [](uint32_t since) {
        if (!goes_on_with_wreck()) return true;
        if (!goes_on(since)) return false;
        save("goes_on_with_wreck");
        check(is_wreck() && deaths() == 1, "the wreck still hangs in the wall, and doesn't fight");
        check(has("ITEM_WEAPON_POWER_BOMB_MAX") > 0 && !is_on(kSphere) && is_on(kDoor), "she has the Power Bomb, and there is no other");
        return true;
    }},
    kUpToWall,
    kLaysPowerBomb,
    kThroughDoor,
    {"goes on with the way open", 400, [](uint32_t since) {
        if (goes_on_with_wreck()) return true;
        if (!goes_on(since)) return false;
        save("goes_on_with_way_open");
        std::printf("  she at %.0f %.0f\n", double(here().x), double(here().y));
        check(here().x > -19500 && !machine() && wall_plays() == "disassembly" && !is_on(kSphere) && has("ITEM_WEAPON_POWER_BOMB_MAX") > 0, "she is in its room with the Power Bomb, it doesn't come back, and the wall is down");
        return true;
    }},
    {"through it again", 900, [](uint32_t since) {
        if (goes_on_with_wreck()) return true;
        press(since % 40 < 20 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        if (here().x > -21300) return false;
        return press(kNone), check(true, "and she can walk through it"), true;
    }},
    {"what is heard with the way open", 10, [](uint32_t) { return check(music_now() == kOpenMusic, "and another one with the way open"), true; }},
};
// Each part, with the music written down.
template <size_t kWhich> bool with_music(uint32_t since) { return tell_music(), kParts[kWhich].step(since); }
template <size_t... kEach> constexpr auto all_with_music(std::index_sequence<kEach...>) { return std::array{Part{kParts[kEach].name, kParts[kEach].most, with_music<kEach>}...}; }
const auto kAll = all_with_music(std::make_index_sequence<std::size(kParts)>());
const std::span<const Part> parts = kAll;
const uint32_t kSteps = 14000;
const int kChecks = 37;

}  // namespace
