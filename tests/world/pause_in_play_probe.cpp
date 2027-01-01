// The game itself, without a window, in the first level: START pauses it and lets it go on, by a made-up gamepad. Samus stands still under the menu whatever is pressed, the clock stops, and our whole map is
// shown; the map of the world shows another area's map, the legend is scrolled, and the map for the pins is opened and closed again. What she has and her Aeion abilities are looked at with the stick, the D-pad and a keyboard, and both pages come for what is new. The options open the page for the controls and the one for how loud the game is, which is heard while that is open, and then each restart is asked for, answered with no and then with yes: from the
// checkpoint, a save station further on, where she had 40 energy, and from the last save, the start of the game with 99. Neither writes anything: the save's files are the same bytes
// before and after. At last she leaves the game by the menu. The dump is MSR_DUMP's; saves go into a folder made for this. A shaking and a camera from before the restart are gone after it.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "title_as_first.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/label.h"
#include "game/menus/menu_calls.h"
#include "game/menus/menu_text.h"
#include "game/menus/menu_looks.h"
#include "game/menus/world_map_areas.h"
#include "game/menus/menu_manager.h"
#include "game/minimap/minimap.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/sound/music_keeper.h"
#include "game/tunables/balance_file.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/action_tags.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_life.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/audio/step_sound.h"
#include "platform/fs/storages.h"
#include "platform/input/controls.h"
#include "platform/system/close_request.h"
#include "upgrades/loudness_page.h"
#include "upgrades/one_view.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 4300, kTooLong = 500;
int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::string wrong_ones;
std::filesystem::path folder;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

void press(const std::string& control, bool down) {
    if (control.starts_with("key ")) {
        SDL_Event key{};
        key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        key.key.scancode = SDL_GetScancodeFromName(control.c_str() + 4), key.key.down = down;
        SDL_PushEvent(&key);
        return;
    }
    if (control.starts_with("stick ")) {
        const bool across = control == "stick left" || control == "stick right", back = control == "stick left" || control == "stick up";
        return void(SDL_SetJoystickVirtualAxis(pad, across ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_LEFTY, Sint16(!down ? 0 : back ? -32767 : 32767)));
    }
    const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), down);
}
void push_stick(float x) { SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, Sint16(x * 32767)); }

float far(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
CEntity* samus() { return game_entities().m_player.get(); }
bool is_in(int32_t state) { return g_game->m_menu_of_play.get() && menu().m_state == state && !menu().m_is_changing; }
bool plays() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
CCameraComponent& camera() { return *game_camera(game_entities()); }
CPlayerLifeComponent& life() { return *dynamic_cast<CPlayerLifeComponent*>(samus()->way(Way::kLife)); }
bool is_at(const std::string& start) {
    const CEntity* const point = game_entities().m_scenario ? game_entities().m_scenario->find(StringId(start.c_str())) : nullptr;
    return point && far(samus()->place.place(), point->place.place()) < 60;
}

std::map<std::string, std::string> saves() {
    std::map<std::string, std::string> all;
    for (const auto& each : std::filesystem::recursive_directory_iterator(folder))
        if (each.is_regular_file()) {
            std::ifstream file(each.path(), std::ios::binary);
            all[each.path().string()] = {std::istreambuf_iterator<char>(file), {}};
        }
    return all;
}

// The buttons are pressed one after another, each once the menu has come to rest, and then `then` waits for `until`.
struct Part {
    const char* name;
    std::vector<const char*> buttons;
    std::function<bool()> until;
    std::function<void()> then;
};

Vector3 stood{0, 0, 0};
float clock_then = 0;
int asked_for_controls = 0;
// The widgets in the list of what can have the focus; 0 when one of them isn't on a stage any more.
uint32_t focusable() {
    for (const FocusNode* node = g_menus->m_focus_list.m_first; node; node = node->m_next)
        if (!node->m_widget->on_stage().m_in_tree) return 0;
    return g_menus->m_focus_list.m_count;
}
uint32_t can_be_chosen = 0;

int loudest = 0;                                     // of the samples that were mixed since it was made 0
std::vector<SoundSettings> kept_loudness;            // as the page asked for
float music_before = 0, effects_before = 0;
const LoudnessPage& page() { return *g_loudness_page; }
bool is_loud(int all, int music, int effects) {
    const SoundSettings& its = page().settings();
    const auto near = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
    return its.all == all && its.music == music && its.effects == effects && near(g_sounds->group_share(sound::kMusic), music_before * float(music) / 100) &&
           near(g_sounds->group_share(sound::kSurroundings), effects_before * float(effects) / 100);
}
bool page_holds() { return page().is_open() && is_in(CIngameMenu::kOptions) && menu().m_chosen == &menu().m_big_buttons[0]; }
std::map<std::string, std::string> written;
std::string first_title;                             // before the game began
const std::string kStation = "ST_SaveStation_004";
bool is_free() { return plays() && samus()->on && !dynamic_cast<const CInputComponent*>(samus()->way(Way::kInput))->is_input_ignored(); }

bool is_area(size_t which) { return menu().m_area == &menu().m_areas[which] && menu().m_chosen == menu().m_area; }
bool shows_areas(std::initializer_list<size_t> which) {
    for (size_t i = 0; i < menu().m_areas.size(); ++i)
        if (menu().m_areas[i].m_base->m_own.m_enabled != (std::ranges::find(which, i) != which.end())) return false;
    return true;
}
bool is_text(const CLabel& line, const char16_t* key) { return line.m_given == key && !line.m_text.empty() && (line.m_text != line.m_given || line.m_given == u"???"); }
bool is_line(const char16_t* key) {
    const auto* const line = dynamic_cast<const CLabel*>(menu().m_of_map.front().get());
    return line && line->m_own.m_enabled && is_text(*line, key);
}
bool map_is_of(const char* level) { return g_minimap->area() && *g_minimap->area() == StringId(level); }
bool is_row(size_t which, const char16_t* key) { return menu().m_list_rows[which]->m_own.m_enabled && menu().m_list_icons[which]->m_own.m_enabled && is_text(*menu().m_list_texts[which], key); }
float alpha_of_row(size_t which) { return menu().m_list_texts[which]->m_own.m_color.a; }
float list_is_at() { return menu().m_list.get()->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y; }
void set_legend(const std::map<std::string, int32_t>& known) {
    for (const char* const sign : {"savestation", "item_missiletank", "teleporter", "energyrecharge", "doorchargeright", "doormissileright", "item_ship", "doorpowerright", "systemmechdna", "itemsphere", "itemenabled", "husk"})
        g_game->m_board.set(StringId("Legend").hash(), StringId(sign), known.contains(sign) ? known.at(sign) : int32_t{0});
}

bool has_only(std::initializer_list<size_t> which) {
    const auto& items = menu().m_items;
    for (size_t i = 0; i < items.size(); ++i) {
        const bool has = std::ranges::find(which, i) != which.end();
        if (!items[i].m_base || !items[i].m_badge || items[i].m_base->m_focusable != has || items[i].m_badge->m_own.m_enabled != has) return false;
    }
    return true;
}
std::u16string count(size_t which) { return menu().m_count_texts[which].get()->m_text; }
std::string picture_of_her() { return menu().m_samus_picture.get()->m_picture_name.c_str(); }
bool has_abilities(std::initializer_list<size_t> which) {
    for (size_t i = 0; i < menu().m_ability_buttons.size(); ++i) {
        const BigMenuButton& each = menu().m_ability_buttons[i];
        const bool has = std::ranges::find(which, i) != which.end();
        if (!each.m_base || !each.m_badge || each.m_base->m_focusable != has || each.m_badge->m_own.m_enabled != has) return false;
    }
    return true;
}
void give(std::initializer_list<const char*> what) {
    for (const char* const item : what) static_cast<CInventoryComponent*>(samus()->way(Way::kInventory))->set(StringId(item), 1);
}
bool is_about(const std::string& key) {
    const CLabel& text = *menu().m_long_text.get();
    return text.m_given == std::u16string(key.begin(), key.end()) && !text.m_text.empty() && text.m_text != text.m_given;
}

bool is_ability(size_t which, const char* key) { return menu().m_chosen == &menu().m_ability_buttons[which] && is_about(key); }
bool page_can_go() { return !menu().m_back.m_is_on; }

// As an item does that she takes, up to where its window goes.
void opens_page(const char* item, const char* native) {
    give({item});
    static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->m_new_item = StringId(item);
    stood = samus()->place.place(), clock_then = g_game->m_time_played;
    check(script::call(native), std::string(native) + " is called");
}
// Pages are turned until the last has been read.
const std::vector<const char*> kReadsAll{"a", "a", "a", "a", "a", "a", "a", "a"};

const std::vector<Part>& all_parts() {
    static uint32_t waited = 0;
    static const auto for_steps = [](uint32_t count) { return [count] { return ++waited > count ? (waited = 0, true) : false; }; };
    static const auto in = [](int32_t state) { return [state] { return is_in(state); }; };
    static const std::vector<Part> parts{
        {"she plays", {}, is_free, [] {
             stood = samus()->place.place(), clock_then = g_game->m_time_played;
             g_open_controls_page = [] { ++asked_for_controls; };
         }},
        {"START", {"start"}, in(CIngameMenu::kPause), [] {
             check(g_game->m_mode->m_name == "MAP_MENU" && g_game->is_paused(), "START: the game is paused, in the menus' mode");
             check(menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseWorldMap] && menu().m_composition.get()->m_own.m_visible, "the menu is there, with the world's map chosen");
             stood = samus()->place.place(), clock_then = g_game->m_time_played;
             push_stick(1);
         }},
        {"the view", {}, for_steps(30), [] {
             push_stick(0);
             check(far(samus()->place.place(), stood) == 0 && g_game->m_time_played == clock_then, "she stands still, and so does the clock, though the stick says to run");
             check(g_one_view->shown() == OneView::Shown::kMenu && g_one_view->ground() > 0, "it lies over the darkened view");
             check(g_map_view->shows_in_pause() && !g_map_view->is_open() && !g_map_view->shows_small(), "with our whole map, and no other");
             const ViewRect view{0, 0, 1920, 1080}, map = g_one_view->map_place(view, 70), screen = g_one_view->parts(view)[0].to;
             check(map.width == 1344 && map.x == 288 && map.y > screen.y + screen.height / 8 && map.y + map.height < screen.y + screen.height * 7 / 8, "which leaves the menu's bars free");
             const auto found = g_one_view->over_map(view);
             check(found.size() == 1 && found[0].to.x == 258 && found[0].to.y == 153 && found[0].to.width == 360 && found[0].to.height == 117, "but not what was found, which lies over the map");
             const CLabel& title = *menu().m_title_line.get();
             check(title.m_given == u"#GUI_AREA_SURFACE_TITLE" && !title.m_text.empty() && title.m_text != title.m_given && menu().m_percent_text.get()->m_text == u"0.0%" && menu().m_pins_text.get()->m_text == u"0",
                   "the menu names the area, where nothing was found and no mark was put");
         }},
        {"the map of the world", {"a"}, in(CIngameMenu::kWorldMapPage), [] {
             check(is_area(0) && shows_areas({0}) && is_line(u"#GUI_AREA_SURFACE"), "A: the map of the world, with the surface alone, which is chosen and named");
             check(!g_map_view->shows_in_pause() && g_one_view->over_map({0, 0, 1920, 1080}).empty() && menu().m_percent_text.get()->m_text == u"0.0%", "our map makes way, and what was found there is said once");
         }},
        {"no other", {"stick up", "stick right", "down"}, for_steps(4), [] {
             check(is_area(0), "no way leads to an area that she doesn't know");
             for (const char* const area : {"s010_area1", "s030_area3"}) keep_as_known(g_minimap->find(StringId(area))->m_data.m_name, StringId(area));
         }},
        {"B on it", {"b"}, for_steps(20), [] { check(is_in(CIngameMenu::kPause) && map_is_of("s000_surface") && g_map_view->shows_in_pause() && g_game->is_paused(), "B: the menu before, with her own map"); }},
        {"area 1", {"a", "down"}, for_steps(4), [] {
             check(is_in(CIngameMenu::kWorldMapPage) && is_area(1) && shows_areas({0, 1, 3}) && is_line(u"#GUI_AREA_AREA_1") && map_is_of("s000_surface"), "the areas that she knows by now are there, and the D-pad's down chooses the next");
         }},
        {"its map", {"a"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kPause) && map_is_of("s010_area1") && g_map_view->shows_in_pause() && menu().m_title_line.get()->m_given == u"#GUI_AREA_AREA_1_TITLE" && g_game->m_scenario == StringId("s000_surface"), "A: its map is shown, and named, and she is where she was");
         }},
        {"B from there", {"b"}, plays, [] { can_be_chosen = focusable(); check(map_is_of("s000_surface") && !g_game->is_paused(), "B: the game, with her own map again");
                                          check(g_music->states().mode() == sound::MusicMode::kInGame, "and the music is that of play again, or no fight could change it"); }},
        {"by the keyboard", {"key Return", "key L", "key S"}, for_steps(4), [] { check(is_in(CIngameMenu::kWorldMapPage) && is_area(1), "by a keyboard as well: Return, L and S choose the area"); }},
        {"and an arrow", {"key Up", "key Down", "key L"}, in(CIngameMenu::kPause), [] { check(map_is_of("s010_area1"), "the arrows too, and L shows its map"); }},
        {"what she has there", {"key E"}, in(CIngameMenu::kStatusPage), [] { check(!g_map_view->shows_in_pause(), "from its map to what she has"); }},
        {"and to play", {"key K"}, plays, [] { check(map_is_of("s000_surface"), "and from there to the game, with her own map"); }},
        {"the pins", {"start", "l", "right", "a", "right", "b", "right"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kPause) && menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseLegend], "the button for the pins opens the map over the menu, B closes it, and the menu is as it was; L changes nothing while she has no Aeion ability, and the D-pad goes along the buttons, past the amiibo's");
             set_legend({});
         }},
        {"the legend", {"a"}, in(CIngameMenu::kLegendPage), [] {
             check(is_row(0, u"#GUI_LEGEND_SAMUS") && is_row(1, u"#GUI_LEGEND_SAMUS_STARSHIP") && !menu().m_list_rows[2]->m_own.m_enabled && !menu().m_list_scrolls, "A: the legend; at the start it has her and her ship, and nothing to scroll");
             check(!g_map_view->shows_in_pause() && g_one_view->over_map({0, 0, 1920, 1080}).empty() && g_one_view->shown() == OneView::Shown::kMenu, "and our map makes way");
         }},
        {"B on that", {"b"}, in(CIngameMenu::kPause), [] { set_legend({{"savestation", 1}, {"item_missiletank", 2}, {"teleporter", 2}, {"energyrecharge", 2}, {"doorchargeright", 2}, {"doormissileright", 1}, {"systemmechdna", 2}, {"itemsphere", 2}, {"itemenabled", 2}, {"husk", 2}}); }},
        {"more signs", {"key L"}, in(CIngameMenu::kLegendPage), [] {
             check(is_row(1, u"#GUI_LEGEND_MISSILE_POD") && is_row(5, u"???") && menu().m_list_scrolls && list_is_at() == 0, "what was on the map is there, with ??? for what she doesn't know yet, and now it goes on below");
         }},
        {"an arrow down", {"key Down", "key S"}, for_steps(10), [] {
             check(list_is_at() < 0 && list_is_at() > 0.75f - menu().m_list.get()->m_own.m_size.y, "a keyboard's arrow down and S move it on");
             SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, 32767);
         }},
        {"down", {}, for_steps(40), [] {
             SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, 0);
             check(list_is_at() < -0.5f && list_is_at() == 0.75f - menu().m_list.get()->m_own.m_size.y, "the stick, held down, to its end");
             check(alpha_of_row(4) == 0 && alpha_of_row(6) == 1 && alpha_of_row(11) == 1, "where a row that has gone under the menu's bar isn't seen");
         }},
        {"up", {"up"}, for_steps(10), [] { check(list_is_at() > 0.75f - menu().m_list.get()->m_own.m_size.y, "and the D-pad's up back"); }},
        {"back from it", {"b"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kPause) && g_map_view->shows_in_pause() && map_is_of("s000_surface") && menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseLegend], "B: the map again, with the same button chosen");
         }},
        {"what she has", {"r"}, in(CIngameMenu::kStatusPage), [] {
             check(has_only({0, 7}) && picture_of_her() == "Samus_power", "R: what Samus has; at the start the Power Beam and missiles, and her suit without anything");
             check(count(0) == u"99 / 99" && count(1).empty() && count(2).find(u" / ") != std::u16string::npos && count(3).empty() && count(4).empty(), "with her energy and missiles counted, and no line for what she can't have");
             check(!g_map_view->shows_in_pause() && g_one_view->over_map({0, 0, 1920, 1080}).empty() && g_one_view->shown() == OneView::Shown::kMenu, "our map makes way");
             check(menu().m_chosen == &menu().m_items[0] && is_about("#GUI_STATUS_POWERBEAM") && menu().m_text_letters >= 0, "the first is chosen, and its text comes letter by letter");
         }},
        {"the text", {"a"}, for_steps(4), [] {
             const CLabel& text = *menu().m_long_text.get();
             check(menu().m_text_letters < 0 && text.m_glyphs > 20 && text.m_glyphs_shown == text.m_glyphs, "A shows all of it");
         }},
        {"another", {"stick down"}, for_steps(4), [] { check(menu().m_chosen == &menu().m_items[7] && is_about("#GUI_STATUS_MISSILE") && menu().m_long_text.get()->m_page == 0, "the stick down: the missiles, with their text"); }},
        {"its next page", {"down"}, for_steps(4), [] { check(menu().m_chosen == &menu().m_items[7] && menu().m_long_text.get()->m_page == 1, "the D-pad down: the text's next page, and the same is chosen"); }},
        {"the page before", {"up"}, for_steps(4), [] { check(menu().m_long_text.get()->m_page == 0 && menu().m_long_text.get()->page_count() == 2, "up: the one before"); }},
        {"L", {"l"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kPause) && g_map_view->shows_in_pause() && g_game->is_paused(), "L: back to the map");
             auto& items = *static_cast<CInventoryComponent*>(samus()->way(Way::kInventory));
             for (const char* const item : {"ITEM_WEAPON_CHARGE_BEAM", "ITEM_WEAPON_ICE_BEAM", "ITEM_VARIA_SUIT", "ITEM_MORPH_BALL"}) items.set(StringId(item), 1);
             items.set(StringId("ITEM_WEAPON_SUPER_MISSILE_MAX"), 10), items.set(StringId("ITEM_WEAPON_SUPER_MISSILE_CURRENT"), 4);
         }},
        {"more of it", {"r", "stick up", "stick right"}, for_steps(4), [] {
             check(has_only({0, 1, 2, 7, 8, 11, 13}) && picture_of_her() == "Samus_Varia" && count(3) == u"4 / 10", "what she was given is there, the suit too, and is counted");
             check(menu().m_chosen == &menu().m_items[11] && is_about("#GUI_STATUS_VARIASUIT"), "from the missiles, chosen last, the Ice Beam is up and the suit right of it");
         }},
        {"by the D-pad", {"left", "left", "left", "left", "left", "left", "left", "right"}, for_steps(4), [] {
             check(menu().m_chosen == &menu().m_items[1] && is_about("#GUI_STATUS_CHARGEBEAM"), "the D-pad's left goes back through all of them in the order of reading, and its right on by one");
         }},
        {"START on it", {"start"}, plays, [] { check(!g_game->is_paused() && far(samus()->place.place(), stood) == 0, "START there leads to the game"); }},
        {"R once more", {"start", "r"}, in(CIngameMenu::kStatusPage), [] { check(menu().m_chosen == &menu().m_items[0], "once the menu was closed the first is chosen again"); }},
        {"B on it", {"b"}, plays, [] {
             check(!g_game->is_paused(), "B there leads to the game as well");
             give({"ITEM_SPECIAL_ENERGY_SCANNING_PULSE", "ITEM_SPECIAL_ENERGY_ENERGY_WAVE", "ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT"});
         }},
        {"her abilities", {"start", "l"}, in(CIngameMenu::kAbilitiesPage), [] {
             check(has_abilities({0, 2, 3}) && !g_map_view->shows_in_pause() && is_ability(0, "#GUI_SPECIALABILITIES_SCANNINGPULSE"), "with three of them L shows them; the first is chosen and told of");
         }},
        {"the stick", {"stick right", "stick left"}, for_steps(4), [] { check(is_ability(2, "#GUI_SPECIALABILITIES_ENERGYWAVE"), "the stick to the right: the one there; to the left there is none yet"); }},
        {"the arrow right", {"key Right"}, for_steps(4), [] { check(is_ability(3, "#GUI_SPECIALABILITIES_PHASEDISPLACEMENT"), "a keyboard's arrow right, which is the D-pad's: the next"); }},
        {"the arrow left", {"key Left", "key Left", "key Left"}, for_steps(4), [] { check(is_ability(0, "#GUI_SPECIALABILITIES_SCANNINGPULSE"), "and left, back to the first and no further"); }},
        {"S and the arrow down", {"key S", "key L", "key Down"}, for_steps(4), [] {
             const CLabel& text = *menu().m_long_text.get();
             check(is_ability(3, "#GUI_SPECIALABILITIES_PHASEDISPLACEMENT") && text.m_page == (text.page_count() > 1 ? 1 : 0), "S, the stick's down: the lowest; the arrow down turns its text's page");
         }},
        {"E", {"key E"}, for_steps(20), [] { check(is_in(CIngameMenu::kPause), "E, which is R: back to the map"); }},
        {"and to the game", {"b"}, plays, [] {}},
        {"a new thing", {}, [] { return plays() && is_free(); }, [] { opens_page("ITEM_WEAPON_WAVE_BEAM", "Game.GoToStateItemStatus"); }},
        {"its page", {}, in(CIngameMenu::kNewItemPage), [] {
             check(g_game->is_paused() && !page_can_go() && is_about("#GUI_STATUS_WAVEBEAM") && g_one_view->shown() == OneView::Shown::kMenu, "the page with what is new comes by itself, and tells of it");
         }},
        {"too early", {"b", "start", "l", "r", "stick left", "left"}, for_steps(20), [] { check(is_in(CIngameMenu::kNewItemPage) && is_about("#GUI_STATUS_WAVEBEAM"), "nothing leads away before it is read"); }},
        {"it is read", kReadsAll, page_can_go, [] { check(is_in(CIngameMenu::kNewItemPage) && menu().m_long_text.get()->m_page == menu().m_long_text.get()->page_count() - 1, "A turns its pages, and with the last B can be pressed"); }},
        {"it goes", {"b"}, plays, [] {
             check(!g_game->is_paused() && !g_game->m_menu_fades_sound && far(samus()->place.place(), stood) == 0, "B: the game goes on where it was");
             opens_page("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD", "Game.GoToStateItemSpecialAbilities");
         }},
        {"a new ability", {"stick right"}, in(CIngameMenu::kNewAbilityPage), [] {
             check(g_game->is_paused() && is_ability(1, "#GUI_SPECIALABILITIES_ENERGYSHIELD"), "a new ability has the other page, and stays the one that is chosen");
         }},
        {"it is read too", kReadsAll, page_can_go, [] {}},
        {"it goes too", {"b"}, plays, [] { check(!g_game->is_paused(), "and it goes the same way");
                                        check(can_be_chosen > 0 && focusable() == can_be_chosen + 1, "all this left nothing behind in the list of what can have the focus: only the button of her second beam came to it"); }},
        {"the menu again", {"start"}, in(CIngameMenu::kPause), [] {}},
        {"START again", {"start"}, plays, [] {
             check(!g_game->is_paused() && far(samus()->place.place(), stood) == 0, "START again: the game goes on, and she is where she was");
             push_stick(1);
         }},
        {"she runs", {}, for_steps(25), [] {
             check(samus()->place.place().x - stood.x > 50 && g_game->m_time_played > clock_then, "she runs as the stick says, and the clock goes");
             check(g_map_view->shows_small() && g_one_view->shown() == OneView::Shown::kHud, "the small map and the HUD are back");
             push_stick(0);
         }},
        {"the options", {"start", "left"}, in(CIngameMenu::kPause), [] { check(menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseOptions], "to the left is the button of the options"); }},
        {"the controls", {"a", "a"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kOptions) && menu().m_chosen == &menu().m_big_buttons[0], "it opens the options, with the controls chosen");
             check(asked_for_controls == 1, "which open the page for them, once");
             check(page().is_offered() && !page().is_open(), "how loud the game is can be set there");
             music_before = g_sounds->group_share(sound::kMusic), effects_before = g_sounds->group_share(sound::kSurroundings);
         }},
        {"how loud", {"y"}, for_steps(20), [] {
             check(page_holds() && page().chosen() == 0 && is_loud(100, 100, 100) && music_before > 0, "Y opens the page, and all is as the game has it");
             loudest = 0;
         }},
        {"heard", {}, for_steps(20), [] {
             check(loudest > 0, "it is heard while the page is open: " + std::to_string(loudest));
             press("left", true);
         }},
        {"softer", {}, for_steps(100), [] {
             press("left", false);
             check(page_holds() && is_loud(0, 100, 100), "left, held: down to 0, and no further");
             loudest = 0;
         }},
        {"silent", {}, for_steps(20), [] {
             check(loudest == 0, "which is silence");
             press("stick right", true);
         }},
        {"louder", {}, for_steps(100), [] {
             press("stick right", false);
             check(is_loud(100, 100, 100), "the stick to the right: up to 100, and no further");
         }},
        {"the music", {"down", "left", "left"}, for_steps(4), [] { check(page().chosen() == 1 && is_loud(100, 90, 100), "down and left: the music alone, in steps of 5"); }},
        {"the effects", {"stick down", "left", "right", "left"}, for_steps(4), [] { check(page().chosen() == 2 && is_loud(100, 90, 95), "and below it all the rest, without the music"); }},
        {"around", {"key S", "key S", "key A"}, for_steps(4), [] { check(page().chosen() == 0 && is_loud(95, 90, 95) && kept_loudness.empty(), "by keys as well, and around from the last to the first"); }},
        {"done", {"b"}, for_steps(20), [] {
             check(!page().is_open() && is_in(CIngameMenu::kOptions) && is_loud(95, 90, 95), "B closes it, and the options are there again");
             check(kept_loudness.size() == 1 && kept_loudness[0].all == 95 && kept_loudness[0].music == 90 && kept_loudness[0].effects == 95, "and what was set is to be kept, once");
         }},
        {"back", {"b"}, in(CIngameMenu::kPause), [] { check(menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseOptions], "B goes back to the menu before, with the same button chosen"); }},
        {"and back", {"b"}, plays, [] {
             check(!g_game->is_paused(), "and once more to the game");
             // A checkpoint further on, with less energy; then what she has changes once more.
             const CEntity* const there = game_entities().m_scenario->find(StringId(kStation.c_str()));
             if (!there) return check(false, "a save station of the level is there");
             life().set_life(40, true);
             samus()->put_at(there->place.place());
             script::call("Game.SaveGame", {"checkpoint", "AProbe", kStation.c_str(), true});
             life().set_life(70, true);
             check(g_game->write_save({}), "the last save is written, which is the start of the game");
         }},
        {"it is written", {}, [] { return !save_is_going_on() && for_steps(10)(); }, [] {
             written = saves();
             check(!written.empty(), "it is there");
         }},
        {"no", {"start", "left", "a", "down", "a"}, in(CIngameMenu::kRestartAtCheckpoint), [] { check(menu().m_chosen == &menu().m_big_buttons[1], "from the checkpoint: the menu asks, with no chosen"); }},
        {"it isn't meant", {"a"}, in(CIngameMenu::kOptions), [] { check(menu().m_chosen == &menu().m_big_buttons[1] && life().m_life == 70, "no: back at the options, and nothing happened");
             // As if the Diggernaut threw rocks: that shaking is for 100 seconds. And a camera that ranks above the one that follows her, and is never over.
             shake_camera(StringId("MANIC_MINER_BOT_ROCK_THROWING"), {0, 0, 0});
             camera().play(StringId("FREECAMERA"), true);
             check(camera().m_shakes.size() == 1 && camera().first()->m_name == StringId("FREECAMERA"), "the camera shakes, and another moves it");
         }},
        {"yes", {"a", "up", "a"}, [] { return is_free() && life().m_life != 70; }, [] {
             check(life().m_life == 40, "yes: she has the energy that she had at the checkpoint");
             check(is_at(kStation), "and is there");
             check(camera().m_shakes.empty() && camera().first()->m_name == StringId("METROID") && camera().m_at_play.size() == 1, "the camera follows her and is still: nothing is left from before");
             check(!g_game->is_paused() && !g_game->m_scenario_is_loading, "the game goes on");
             stood = samus()->place.place();
             push_stick(-1);
         }},
        {"she runs from there", {}, for_steps(30), [] {
             check(far(samus()->place.place(), stood) > 50 && g_one_view->shown() == OneView::Shown::kHud, "she hears the stick, and the HUD is there");
             push_stick(0);
             check(saves() == written, "the save's files are as they were");
         }},
        {"from the save", {"start", "left", "a", "down", "down", "a"}, in(CIngameMenu::kRestartAtSave), [] { check(menu().m_chosen == &menu().m_big_buttons[1], "from the last save: the menu asks, with no chosen"); }},
        {"B is no", {"b"}, in(CIngameMenu::kOptions), [] { check(menu().m_chosen == &menu().m_big_buttons[2] && life().m_life == 40, "B: back at the options, and nothing happened"); }},
        {"yes again", {"a", "up", "a"}, [] { return is_free() && life().m_life != 40; }, [] {
             check(life().m_life == 99, "yes: she has the energy of the save");
             check(is_at("StartPoint0"), "and is at the start of the game");
             check(!g_game->is_paused() && plays(), "the game goes on");
         }},
        {"nothing is written", {}, for_steps(40), [] { check(!save_is_going_on() && saves() == written, "and the save's files are still as they were, to the byte"); }},
        {"to leave", {"start", "left", "a", "up", "a"}, in(CIngameMenu::kSureToLeave), [] { check(menu().m_chosen == &menu().m_big_buttons[1], "to leave: the menu asks, with no chosen"); }},
        {"no again", {"b"}, in(CIngameMenu::kOptions), [] { check(menu().m_chosen == &menu().m_big_buttons[3], "B: back at the options"); }},
        {"yes at last", {"a", "up", "a"}, [] { return g_game->m_mode->m_name == "MAINMENU"; }, [] { check(!g_game->is_paused(), "yes: back at the title"); }},
        {"the title", {}, for_steps(60), [] {
             check(g_game->m_mode->m_name == "MAINMENU" && saves() == written, "which stays, and nothing was written");
             check(title_now() == first_title, "behind it is what was there at first, and no Samus: " + title_now() + "; at first " + first_title);
         }},
    };
    return parts;
}

void at_step(uint32_t frame) {
    // As Init.CreateNewGameData does. That the level is asked for here, and not by the title's menu, is this test's own way.
    if (frame == kAsk) {
        first_title = title_now();
        g_game->begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        g_game->ask_for_mode(String("INGAME"));
        g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        g_game->m_skip_recovery_once = true;         // the game would restart first
    }
    if (frame < kPut) return;
    if (frame == kPut) start_action(*samus(), "relax", kOnlyAfter);   // the level's script has her wait as one who uses the ship
    static size_t part = 0, button = 0;
    static uint32_t since = frame, last = 0;
    static const char* held = nullptr;
    SDL_UpdateJoysticks();
    if (part == all_parts().size()) return;
    const Part& now = all_parts()[part];
    if (held && frame >= last + 2) press(held, false), held = nullptr;
    if (frame > since + kTooLong) {
        std::printf("%u: state %d, button %zu\n", frame, g_game->m_menu_of_play.get() ? menu().m_state : -1, button);
        check(false, std::string("it comes to an end: ") + now.name);
        part = all_parts().size();
        return request_close();
    }
    if (frame < last + 10) return;
    if (button < now.buttons.size()) {
        if (menu().m_is_changing) return;
        press(held = now.buttons[button++], true);
        last = frame;
        return;
    }
    if (!now.until()) return;
    std::printf("%u: %s\n", frame, now.name);
    now.then();
    ++part, button = 0, since = frame;
    if (part == all_parts().size()) request_close();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    folder = std::filesystem::temp_directory_path() / ("msr-pause-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !input.start()) return std::fprintf(stderr, "SDL has no gamepads: %s\n", SDL_GetError()), 1;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        pad = id ? SDL_OpenJoystick(id) : nullptr;
        if (!pad) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(pad, trigger, SDL_JOYSTICK_AXIS_MIN);
        saving().keep_in(saves.get());
        g_keep_loudness = [](const SoundSettings& its) { kept_loudness.push_back(its); };
        audio::on_mixed = [](const int16_t* samples, uint32_t pairs) { for (uint32_t i = 0; i < 2 * pairs; ++i) loudest = std::max(loudest, std::abs(int(samples[i]))); };
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 101;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
