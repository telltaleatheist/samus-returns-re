// What comes after the Diggernaut of Area 7 is beaten, for the tests that play it: its last scene, the Power Bomb that it leaves, its wreck in the wall, and the door behind it.
#pragma once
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
[[maybe_unused]] int deaths() {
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

const Part kItsLastScene = {"its last scene", 1200, [](uint32_t since) {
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
}};
const Part kTakesPowerBomb = {"takes the power bomb", 900, [](uint32_t since) {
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
}};
const Part kUpToWall = {"up to the wall", 300, [](uint32_t since) {
    press({kLeft});
    if (since < 240) return false;
    check(here().x > -20400 && is_wreck(), "the wreck's arm bars the way");
    return true;
}};
const Part kLaysPowerBomb = {"lays a power bomb", 900, [](uint32_t since) {
    static bool falls = false;
    press(!is_ball() ? since % 16 < 8 ? std::vector{kDown} : kNone : since < 100 ? std::vector{kMissiles} : since < 104 ? std::vector{kMissiles, kFires} : kNone);
    if (!falls && machine() && begins(plays(*machine().own), "disassembling")) falls = true, std::printf("  it falls apart after %u steps\n", since);
    if (since % 40 == 20 && since < 300) save("bomb_" + std::to_string(1000 + since));
    if (since < 400) return false;
    check(falls && !machine() && wall_plays() == "disassembly" && is_kept("manicMinerDisassembled"), "it goes off, the wreck falls apart until nothing is left of it, and the wall comes down");
    return true;
}};
const Part kThroughDoor = {"on through the door", 900, [](uint32_t since) {
    press(is_ball() ? since % 16 < 8 ? std::vector{kUp} : kNone : since % 40 < 20 ? std::vector{kLeft, kFires} : std::vector{kLeft});
    if (here().x > -21300) return false;
    return press(kNone), check(true, "she walks on, through the door behind it"), save("behind_the_door"), true;
}};

}  // namespace
