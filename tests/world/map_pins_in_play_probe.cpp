// The game itself, without a window, in the first level: the player's pins on the whole map, by a made-up gamepad and by a keyboard. The cursor goes from square to square, the list is opened
// on one, and pins are placed, changed and removed, up to the ten that there can be and all of them at once. Samus stands still meanwhile. A checkpoint keeps them as the original's save has
// them, and gives them back. The pause menu's button opens the same map. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"
#include "game/minimap/minimap_drawing.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/action_tags.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/text/texts.h"
#include "platform/fs/storages.h"
#include "platform/input/controls.h"
#include "platform/system/close_request.h"
#include "upgrades/map_view.h"
#include "upgrades/one_view.h"
#include "upgrades/panel.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 3000, kTooLong = 500;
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
    if (control == "second right") return void(SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX, Sint16(down ? 32767 : 0)));
    if (control.starts_with("stick ")) {
        const bool across = control == "stick left" || control == "stick right", back = control == "stick left" || control == "stick up";
        return void(SDL_SetJoystickVirtualAxis(pad, across ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_LEFTY, Sint16(!down ? 0 : back ? -32767 : 32767)));
    }
    const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), down);
}

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
CEntity* samus() { return game_entities().m_player.get(); }
bool is_in(int32_t state) { return g_game->m_menu_of_play.get() && menu().m_state == state && !menu().m_is_changing; }
bool plays() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
bool is_free() { return plays() && samus()->on && !dynamic_cast<const CInputComponent*>(samus()->way(Way::kInput))->is_input_ignored(); }

// The buttons are pressed one after another, and then `then` waits for `until`.
struct Part {
    const char* name;
    std::vector<const char*> buttons;
    std::function<bool()> until;
    std::function<void()> then;
};

using Does = MapCursor::Row::Does;
Vector3 stood{0, 0, 0};
int32_t column = 0, row = 0;             // where she is on the map
const MapCursor& cursor() { return g_map_view->cursor(); }
MinimapScenario& its() { return *g_minimap->m_shown; }
int32_t placed() { return int32_t(MinimapScenario::kPins) - its().count_free_pins(); }
bool cursor_is_at(int32_t across, int32_t up) { return g_map_view->is_open() && cursor().column() == column + across && cursor().row() == row + up; }
uint8_t pin_at(int32_t across, int32_t up) { return its().pin_at(column + across, row + up); }
bool list_is_of(std::initializer_list<Does> does, size_t chosen) {
    const auto& list = cursor().list();
    return cursor().chosen() == chosen && std::ranges::equal(list, does, {}, &MapCursor::Row::does);
}
bool stands() { return samus()->place.place().x == stood.x && samus()->place.place().y == stood.y; }
bool is_hers() { return is_her_map(*g_minimap); }
MinimapScenario* other_map() { return g_minimap->find(StringId(kWorldMapAreas[1].m_name)); }
std::vector<MinimapCell*> hidden;        // squares with a sign, as if she had never been there
std::vector<uint8_t> states;
int32_t left_end = 0;
int drawn() {
    int count = 0;
    for (const MapPicture& each : map_pictures(*g_minimap, 0))
        for (size_t i = 0; i < MinimapScenario::kPins; ++i) {
            if (its().m_pin_kinds[i] < 0x80) continue;
            const Vector2 at = pin_place(its().m_data, its().m_pin_columns[i], its().m_pin_rows[i]);
            const game::Color color = pin_color(its().m_pin_kinds[i]);
            count += each.m_place.x == at.x && each.m_place.y == at.y && each.m_color.r == color.r && each.m_color.g == color.g && each.m_color.b == color.b;
        }
    return count;
}
// Three bytes a pin, as the save has them.
std::vector<uint8_t> kept() {
    std::vector<uint8_t> bytes;
    g_game->m_checkpoint_board.get(its().m_data.m_name.hash(), StringId("MarkersState"), &bytes);
    return bytes;
}
std::vector<uint8_t> now_there() {
    std::vector<uint8_t> all;
    for (size_t i = 0; i < MinimapScenario::kPins; ++i) all.insert(all.end(), {its().m_pin_columns[i], its().m_pin_rows[i], its().m_pin_kinds[i]});
    return all;
}

// The map's words with other letters that lack one: a line with that one is in the game's font, the others in these, none in both.
struct Drawn : gfx::Renderer {
    size_t corners = 0;
    void clear(const gfx::ScreenClear&) override {}
    bool copy_picture(const gfx::PictureCopy&) override { return false; }
    void draw(const gfx::DrawSettings& s, const gfx::Draw& what) override { corners += s.textures[0].texels ? what.count : 0; }
};
void other_letters() {
    std::vector<std::u16string> lines;
    OtherLetters others;
    others.has = [](std::u16string_view text) { return text.find(u'q') == text.npos; };
    others.width_of = [](std::u16string_view text, float size, int) { return float(text.size()) * size; };
    others.draw = [&](gfx::Renderer&, const ViewRect&, int, const std::vector<TextLine>& drawn) { for (const TextLine& each : drawn) lines.push_back(each.text); };
    const auto before = std::exchange(g_map_words, [](const std::string& which) { return which == "help" ? std::u16string(u"ab") : std::u16string(u"qqq"); });
    const auto corners_with = [&](const OtherLetters* letters) {
        Drawn drawn;
        cursor().draw_words(drawn, {0, 0, 1280, 720}, 100, 720, u"cd", 0, letters);
        return drawn.corners;
    };
    const size_t all = corners_with(nullptr);
    check(all > 7 * 6 && lines.empty(), "without other letters the map's words are in the game's");
    const size_t few = corners_with(&others);
    check(few == 3 * 6 && std::ranges::count(lines, u"ab") == 1 && std::ranges::count(lines, u"cd") == 1 && std::ranges::count(lines, u"qqq") == 0,
          "with them only a line that they lack a letter for, and the whole of it: " + std::to_string(few));
    g_map_words = before;
}

constexpr Does kPin = Does::kPin, kRemove = Does::kRemove, kRemoveAll = Does::kRemoveAll;

float clock_then = 0;                                // as the whole map was open
// Death in a step between the map and the page put the menu to rest under the menus' mode, for good.
void play_waited(const std::string& button) { check(g_game->m_game_time == clock_then, button + ": play has no step more before the page"); }

const std::vector<Part>& all_parts() {
    static uint32_t waited = 0;
    static const auto for_steps = [](uint32_t count) { return [count] { return ++waited > count ? (waited = 0, true) : false; }; };
    static const std::vector<Part> parts{
        {"she plays", {}, is_free, [] {
             stood = samus()->place.place(), column = g_minimap->m_last_column, row = g_minimap->m_last_row;
             for (int32_t across = -5; across <= 5; ++across)         // squares about her, as if she had been there
                 for (int32_t up = -2; up <= 2; ++up)
                     if (MinimapCell* const cell = its().cell(column + across, row + up)) cell->m_state |= MinimapCell::kBeenThere;
             for (MinimapCell* const each : {its().cell(column - 2, row), its().cell(column + 2, row)}) check(each && each->m_square, "the map has squares to both of her sides");
         }},
        {"the map", {"map"}, for_steps(5), [] {
             check(cursor_is_at(0, 0) && cursor().list().empty() && placed() == 0, "the map's button: the whole map, with the cursor where she is, and no pin");
             other_letters();
             check(cursor().signs() == text::g_texts->with_keys(u"#GUI_LEGEND_SAMUS") + u", " + text::g_texts->with_keys(u"#GUI_LEGEND_SAMUS_STARSHIP"), "she and her ship are named, by the legend's words");
             const StringId legend("Legend");
             g_game->m_board.set(legend.hash(), StringId("doorchargeright"), int32_t{2}), g_game->m_board.set(legend.hash(), StringId("itemenabled"), int32_t{1});
             const char *const door = legend_text_of(StringId("doorchargeleft")), *const item = legend_text_of(StringId("itemenabledheat"));
             check(door && door == std::string("#GUI_LEGEND_CHARGE_BEAM_DOOR") && item && item == std::string("???") && !legend_text_of(StringId("elevatorfull")), "a door's other half too, ??? for what she doesn't know, and nothing for an elevator");
         }},
        {"right", {"right", "right"}, for_steps(3), [] { check(cursor_is_at(2, 0) && stands() && cursor().signs().empty(), "the D-pad moves the cursor square by square, and not her"); }},
        {"left", {"stick left", "stick left", "stick left"}, for_steps(3), [] { check(cursor_is_at(-1, 0) && stands(), "so does the stick"); }},
        {"held", {}, for_steps(1), [] { press("right", true); }},
        {"it goes on", {}, for_steps(30), [] {
             press("right", false);
             const int32_t far = cursor().column() - column;
             check(far >= 4 && cursor().row() == row, "and while a direction is held it goes on by itself: " + std::to_string(far));
         }},
        {"back", {"map", "map"}, for_steps(3), [] { check(cursor_is_at(0, 0), "the map's button closes the map and opens it anew, with the cursor on her"); }},
        {"the list", {"left", "a"}, for_steps(3), [] {
             check(list_is_of({kPin, kPin, kPin, kPin, kPin}, 0) && std::ranges::all_of(cursor().list(), &MapCursor::Row::can_be), "A on a square opens the list with the five pins");
         }},
        {"the second", {"down", "a"}, for_steps(3), [] {
             check(cursor().list().empty() && placed() == 1 && pin_at(-1, 0) == 0x82 && drawn() == 1 && its().m_pins_changed, "down and A: the second is there, and drawn");
         }},
        {"on a pin", {"a"}, for_steps(3), [] { check(list_is_of({kPin, kPin, kPin, kPin, kPin, kRemove, kRemoveAll}, 1), "A on it: the list has it chosen, and can remove it"); }},
        {"another", {"stick down", "a"}, for_steps(3), [] { check(placed() == 1 && pin_at(-1, 0) == 0x84, "another in its place, by the stick: there is still one"); }},
        {"up and around", {"a", "down", "down", "down", "down", "down", "a"}, for_steps(3), [] { check(placed() == 1 && pin_at(-1, 0) == 0x81, "the list goes around from its end to its beginning"); }},
        {"B on the list", {"a", "b"}, for_steps(3), [] { check(g_map_view->is_open() && cursor().list().empty() && placed() == 1 && cursor_is_at(-1, 0), "B closes the list alone"); }},
        {"B on the map", {"b"}, for_steps(20), [] { check(!g_map_view->is_open() && plays() && stands() && placed() == 1, "B once more the map, and she doesn't jump"); }},
        {"by keys", {"key M", "key Right", "key D", "key L", "key L"}, for_steps(3), [] { check(cursor_is_at(2, 0) && placed() == 2 && pin_at(2, 0) == 0x81, "by a keyboard: M, an arrow, D, and L twice place the last kind again"); }},
        {"removed", {"key L", "key S", "key S", "key S", "key S", "key S", "key L"}, for_steps(3), [] { check(placed() == 1 && pin_at(2, 0) == 0 && pin_at(-1, 0) == 0x81 && drawn() == 1, "S to the end of the pins, and L removes it"); }},
        {"closed by keys", {"key K"}, for_steps(20), [] {
             check(!g_map_view->is_open() && plays() && stands(), "K closes the map");
             check(script::call("Game.SaveGame", {"checkpoint", "AProbe", "StartPoint0", true}), "a checkpoint");
         }},
        {"it is kept", {}, for_steps(20), [] { check(kept().size() == 30 && kept() == now_there() && kept()[2] == 0x81, "the pin is kept with the checkpoint as the original keeps it"); }},
        {"many", {"map"}, for_steps(3), [] {
             for (int32_t across = -5; placed() < 9; ++across)
                 for (int32_t up = -2; up <= 2 && placed() < 9; ++up)
                     if ((across || up) && its().can_hold_pin(column + across, row + up)) its().add_pin(column + across, row + up, 0x88);
             check(placed() == 9 && drawn() == 9, "nine are there, by the game's own way");
         }},
        {"the list's end", {"a", "up"}, for_steps(3), [] { check(list_is_of({kPin, kPin, kPin, kPin, kPin, kRemoveAll}, 5), "up from the first goes to all of them, and there is none here to remove"); }},
        {"it asks", {"a"}, for_steps(3), [] { check(list_is_of({Does::kYes, Does::kNo}, 1) && cursor().asks() && placed() == 9, "A asks first, with no chosen"); }},
        {"back from that", {"b"}, for_steps(3), [] { check(list_is_of({kPin, kPin, kPin, kPin, kPin, kRemoveAll}, 5) && !cursor().asks(), "B: the list again"); }},
        {"no", {"a", "a"}, for_steps(3), [] { check(cursor().list().empty() && placed() == 9, "no: all are still there"); }},
        {"the tenth", {"a", "a"}, for_steps(3), [] { check(placed() == 10 && pin_at(0, 0) == 0x81, "the tenth is placed"); }},
        {"no more", {"right", "right", "a"}, for_steps(3), [] {
             check(pin_at(2, 0) == 0 && list_is_of({kPin, kPin, kPin, kPin, kPin, kRemoveAll}, 5) && !cursor().list()[0].can_be && !cursor().list()[4].can_be, "for an eleventh the five are dark, and only all of them can be chosen");
         }},
        {"still another", {"b", "left", "left", "a", "down", "a"}, for_steps(3), [] { check(placed() == 10 && pin_at(0, 0) == 0x82, "but one that is there can be changed"); }},
        {"all", {"a", "up", "up", "a", "up", "a"}, for_steps(3), [] { check(placed() == 0 && drawn() == 0 && cursor().list().empty() && g_map_view->is_open(), "yes: none is left"); }},
        {"larger", {"key O"}, for_steps(8), [] { check(std::fabs(g_map_view->zoom() - 1.3f) < 0.001f && cursor_is_at(0, 0), "the Super Missiles' key makes the map larger, by one step"); }},
        {"held larger", {}, for_steps(1), [] { press("key O", true); }},
        {"as large as it gets", {}, for_steps(40), [] {
             press("key O", false);
             check(std::fabs(g_map_view->zoom() - 1.5f) < 0.001f, "and held on to the largest that the settings allow: " + std::to_string(g_map_view->zoom()));
         }},
        {"smaller", {"key U", "key U", "key U"}, for_steps(8), [] { check(g_map_view->zoom() == 1, "the Morph Ball's makes it smaller, down to where all that she knows is seen"); }},
        {"the second stick", {}, for_steps(1), [] { press("left", true); }},
        {"as far as it goes", {}, for_steps(60), [] { press("left", false), press("second right", true), left_end = cursor().column(); }},
        {"fast", {}, for_steps(4), [] {
             check(cursor().column() == left_end + 1, "the second stick goes one square and waits, as the first does");
         }},
        {"faster", {}, for_steps(15), [] {
             press("second right", false);
             check(cursor().column() >= left_end + 7, "and then goes a square a step: " + std::to_string(cursor().column() - left_end));
         }},
        {"back to her", {"map_to_samus"}, for_steps(3), [] { check(cursor_is_at(0, 0), "a click of the left stick brings the cursor back to her"); }},
        {"one kind", {"y"}, for_steps(3), [] {
             const int lit = g_map_view->lit_kind();
             check(lit == legend_number_of(StringId("item_ship")), "Y lights up a kind of sign that she knows: " + std::string(lit > 0 ? legend_text_at(lit) : "none"));
         }},
        {"none", {"y"}, for_steps(3), [] {
             check(g_map_view->lit_kind() == 0, "it is the only one: then all are as ever");
             for (const MinimapSquare& square : its().m_data.m_squares)
                 for (const MinimapSign& sign : square.m_signs)
                     if (MinimapCell* const cell = its().cell(square.m_column, square.m_row); sign.m_has_picture && cell->m_state & 3) hidden.push_back(cell), states.push_back(cell->m_state), cell->m_state &= uint8_t(~3);
         }},
        {"nothing unseen", {"y"}, for_steps(3), [] {
             check(!hidden.empty() && g_map_view->lit_kind() == 0, "and none that lies where she hasn't been");
             for (size_t i = 0; i < hidden.size(); ++i) hidden[i]->m_state = states[i];
             clock_then = g_game->m_game_time;
         }},
        {"what she has", {"r"}, [] { return is_in(CIngameMenu::kStatusPage); }, [] { check(!g_map_view->is_open() && g_game->m_mode->m_name == "MAP_MENU", "R opens the menu's page of what she has"), play_waited("R"); }},
        {"back to the map", {"b"}, [] { return g_map_view->is_open(); }, [] { check(menu().m_state == CIngameMenu::kPlay && cursor_is_at(0, 0) && stands(), "B there leads back to the map"); }},
        {"once more", {"r"}, [] { return is_in(CIngameMenu::kStatusPage); }, [] { check(!g_map_view->is_open(), "from which R opens it again"); }},
        {"and to her", {"b", "b"}, plays, [] { check(!g_map_view->is_open() && stands(), "B, and B on the map: she plays on"); }},
        {"the map again", {"map"}, [] { return g_map_view->is_open(); }, [] { clock_then = g_game->m_game_time; }},
        {"the planet", {"x"}, [] { return is_in(CIngameMenu::kWorldMapPage); }, [] { check(!g_map_view->is_open(), "X opens the menu's map of the world"), play_waited("X"); }},
        {"back from it", {"b"}, [] { return g_map_view->is_open(); }, [] {
             check(cursor_is_at(0, 0) && is_hers(), "B there: the map");
             keep_as_known(other_map()->m_data.m_name, other_map()->m_data.m_levels[0]);
         }},
        {"another area", {"x", "down", "a"}, [] { return g_map_view->is_open(); }, [] {
             check(&its() == other_map() && !is_hers() && menu().m_state == CIngameMenu::kPlay, "A on another area: its map");
             check(cursor().signs().find(text::g_texts->with_keys(u"#GUI_LEGEND_SAMUS")) == std::u16string::npos, "without her on it");
         }},
        {"hers again", {"map_to_samus"}, for_steps(3), [] { check(is_hers() && cursor_is_at(0, 0), "the click of the stick shows hers again, with the cursor on her"); }},
        {"and closed from another", {"x", "down", "a", "b"}, plays, [] {
             check(is_hers() && !g_map_view->is_open() && stands() && g_minimap->m_last_column == column && g_minimap->m_last_row == row, "closed from another area's, the map of play is hers");
         }},
        {"from the checkpoint", {"start", "left", "a", "down", "a", "up", "a"}, [] { return is_free() && placed() == 1; }, [] {
             check(pin_at(-1, 0) == 0x81 && drawn() == 1, "from the checkpoint the pin that it kept is there again");
             stood = samus()->place.place(), column = g_minimap->m_last_column, row = g_minimap->m_last_row;
         }},
        {"the picture is light again", {}, for_steps(40), [] {}},
        {"the pause menu", {"start", "right"}, for_steps(3), [] { press("stick right", true); }},
        {"by the pause menu", {"a"}, for_steps(20), [] {
             press("stick right", false);
             check(is_in(CIngameMenu::kPause) && cursor_is_at(0, 0) && g_one_view->over_map({0, 0, 1920, 1080}).empty(), "the pause menu's button for the pins opens the same map, and the cursor doesn't move by the stick that was held before");
         }},
        {"one there", {"right", "a", "a"}, for_steps(3), [] { check(placed() == 2 && pin_at(1, 0) & 0x80, "a pin is placed there"); }},
        {"B from there", {"b"}, for_steps(20), [] {
             check(is_in(CIngameMenu::kPause) && !g_map_view->is_open() && g_map_view->shows_in_pause() && menu().m_pins_text.get()->m_text == u"2", "B: the menu again, which counts two");
         }},
        {"and to play", {"b"}, for_steps(30), [] { check(plays() && stands() && placed() == 2, "and B once more: the game"); }},
    };
    return parts;
}

void at_step(uint32_t frame) {
    // As Init.CreateNewGameData does. That the level is asked for here, and not by the title's menu, is this test's own way.
    if (frame == kAsk) {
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
        if (!g_game->m_menu_of_play.get() || (menu().m_is_changing && !g_map_view->is_open())) return;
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
    folder = std::filesystem::temp_directory_path() / ("msr-pins-" + std::to_string(std::random_device()()));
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
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 59;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
