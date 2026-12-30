// The game itself, without a window, with the end of the Diggernaut of Area 7. Samus loses to it once, and finds it whole. Then it is beaten: two pairs of the ring's contacts are gone, her last bomb takes the third, and its last scene plays.
// She breaks the sphere that it leaves, takes the Power Bomb and lays one: the wreck falls apart, the wall comes down, and she walks on through the door behind it.
// The argument is what the random numbers begin with, moves when she comes and when she lays a bomb, and says which arm goes first. With 2 the game is saved and gone on with from its files once the way is open, with the others while the wreck
// still hangs in the wall.
#include "diggernaut_ring_in_play.h"

#include "game/menus/ingame_menu.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "new_item_page.h"

namespace {

constexpr const char *kSphere = "LE_PowerUp_Powerbomb", *kWall = "LE_ManicMinerWall", *kDoor = "Door024";
constexpr const char* kScene = "cutscenes/manicminerbotdeath/takes/01/manicminerbotdeath01.bmscu";

bool is_kept(const char* name) {
    bool is = false;
    return g_game->m_board.get(GameObject::blackboard_section_of(StringId("s070_area7")).hash(), StringId(name), &is) && is;
}
int deaths() {
    int32_t all = 0;
    g_game->m_board.get(GameObject::blackboard_section_of(StringId("s070_area7")).hash(), StringId("entity_SG_ManicMinerBot_deaths"), &all);
    return all;
}
std::string wall_plays() { return thing(kWall) ? plays(*thing(kWall)) : "nothing"; }
bool is_on(const char* name) { return thing(name) && thing(name)->on; }
bool is_wreck() {
    const Machine it = machine();
    return it && it.own->on && it.life->is_dead() && begins(plays(*it.own), "deathloop") && wall_plays() == "demolish";
}
bool goes_on_with_wreck() { return first_number != 2; }

CIngameMenu& menu() { return *static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()); }
void press_key(SDL_Scancode key, bool& is_down, bool down) {
    if (std::exchange(is_down, down) == down) return;
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key, event.key.down = down;
    keyboard->handle_event(event);
}
// The keys that close a message, and the page after it.
void says_yes(bool down) {
    static bool is_down = false;
    press_key(SDL_SCANCODE_L, is_down, down);
}
void goes_back(bool down) {
    static bool is_down = false;
    press_key(SDL_SCANCODE_K, is_down, down);
}
float has(const char* item) { return static_cast<const CInventoryComponent*>(her().way(Way::kInventory))->amount(StringId(item)); }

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
        if (since == 0) life_of(her())->set_life(1, false);
        if (since == 30) {
            hits(machine(), kMissile, "head");
            Hit hit;
            hit.m_damage = 100, hit.m_by = machine().own;
            life_of(her())->hit(hit);
        }
        if (!died && life_of(her())->is_dead()) died = since;
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            menu().on_activated(yes);
        }
        if (!died || life_of(her())->is_dead() || since < died + 170) return false;
        std::printf("  she dies after %u steps, and goes on at %.0f %.0f\n", died, double(here().x), double(here().y));
        check(here().x > -17900 && !machine() && deaths() == 0 && !is_kept("manicMinerDead"), "it can beat her, and she goes on before its door");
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
    {"its last scene", 1200, [](uint32_t since) {
        static bool plays_it = false;
        if (since == 5) plays_it = g_cutscenes.plays() && std::strcmp(g_cutscenes.take().m_name.c_str(), kScene) == 0;
        if (since % 100 == 20) save("death_" + std::to_string(1000 + since));
        if (since < 10 || g_cutscenes.plays()) return false;
        std::printf("  over after %u steps, she at %.0f %.0f\n", since, double(here().x), double(here().y));
        check(plays_it && since > 800, "its last scene begins at once, and plays to its end");
        check(is_wreck() && is_kept("manicMinerDead"), "its wreck hangs in the wall");
        check(is_on(kSphere) && is_on(kDoor), "the sphere with the Power Bomb is there, and the door behind the wall");
        check(!is_ball() && here().y < kGround + 60 && std::fabs(here().x - thing(kSphere)->place.place().x) < 300, "she stands beside it");
        return true;
    }},
    {"takes the power bomb", 900, [](uint32_t since) {
        static uint32_t told = 0;
        if (menu().m_message.m_is_open) return told = since, press(kNone), says_yes(since % 8 < 4), false;
        if (is_on_new_page(menu())) {
            const bool is_read = new_page_is_read(menu());
            says_yes(!is_read && since % 8 < 4), goes_back(is_read && since % 8 < 4);
            return told = since, press(kNone), false;
        }
        says_yes(false), goes_back(false);
        if (!told) return press(since < 30 ? kNone : since < 33 ? std::vector{kDown} : since > 60 && since < 120 && since % 16 < 8 ? std::vector{kFires} : since > 140 ? std::vector{kLeft} : kNone), false;
        press(kNone);
        if (since < told + 60) return false;
        save("has_it");
        check(has("ITEM_WEAPON_POWER_BOMB_MAX") > 0 && has("ITEM_WEAPON_POWER_BOMB_CURRENT") == has("ITEM_WEAPON_POWER_BOMB_MAX") && !is_on(kSphere), "she shoots the sphere, and takes the Power Bomb with its message");
        return true;
    }},
    {"goes on with the wreck there", 400, [](uint32_t since) {
        if (!goes_on_with_wreck()) return true;
        if (!goes_on(since)) return false;
        save("goes_on_with_wreck");
        check(is_wreck() && deaths() == 1, "the wreck still hangs in the wall, and doesn't fight");
        check(has("ITEM_WEAPON_POWER_BOMB_MAX") > 0 && !is_on(kSphere) && is_on(kDoor), "she has the Power Bomb, and there is no other");
        return true;
    }},
    {"up to the wall", 300, [](uint32_t since) {
        press({kLeft});
        if (since < 240) return false;
        check(here().x > -20400 && is_wreck(), "the wreck's arm bars the way");
        return true;
    }},
    {"lays a power bomb", 900, [](uint32_t since) {
        static bool falls = false;
        press(!is_ball() ? since % 16 < 8 ? std::vector{kDown} : kNone : since < 100 ? std::vector{kMissiles} : since < 104 ? std::vector{kMissiles, kFires} : kNone);
        if (!falls && machine() && begins(plays(*machine().own), "disassembling")) falls = true, std::printf("  it falls apart after %u steps\n", since);
        if (since % 40 == 20 && since < 300) save("bomb_" + std::to_string(1000 + since));
        if (since < 400) return false;
        check(falls && !machine() && wall_plays() == "disassembly" && is_kept("manicMinerDisassembled"), "it goes off, the wreck falls apart until nothing is left of it, and the wall comes down");
        return true;
    }},
    {"on through the door", 900, [](uint32_t since) {
        press(is_ball() ? since % 16 < 8 ? std::vector{kUp} : kNone : since % 40 < 20 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        if (here().x > -21300) return false;
        return press(kNone), check(true, "she walks on, through the door behind it"), save("behind_the_door"), true;
    }},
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
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 14000;
const int kChecks = 31;

}  // namespace
