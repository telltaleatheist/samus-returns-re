// The game itself, without a window, in the first level: what the 3DS's lower screen was touched for in play, by a made-up gamepad and by a keyboard. The Morph Ball and back, the Ice Beam and back,
// the Super Missiles while their button is held, and the Grapple Beam; first without any of them, which changes nothing. The Grapple Beam's gun, which isn't ported, has a
// stand-in here, a power beam's, with the item of the real one. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/combat/guns.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/sprite.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/action_tags.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "platform/fs/storages.h"
#include "platform/input/controls.h"
#include "platform/system/close_request.h"
#include "upgrades/map_view.h"
#include "upgrades/one_view.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 4000, kTooLong = 500;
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
    const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    const int source = gamepad_source(ControlSettings{}.buttons[at][0]);
    if (source < SDL_GAMEPAD_BUTTON_COUNT) SDL_SetJoystickVirtualButton(pad, source, down);
    else SDL_SetJoystickVirtualAxis(pad, source == kLeftTrigger ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, down ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
}

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
CEntity* samus() { return game_entities().m_first_player.get(); }
CEntity* ball() { return game_entities().m_second_player.get(); }
CEntity* who() { return game_entities().m_player.get(); }
CInputComponent& input_part() { return *dynamic_cast<CInputComponent*>(who()->way(Way::kInput)); }
CGunComponent& guns() { return *static_cast<CGunComponent*>(samus()->way(Way::kGun)); }
CInventoryComponent& items() { return *static_cast<CInventoryComponent*>(samus()->way(Way::kInventory)); }
bool is_in(int32_t state) { return g_game->m_menu_of_play.get() && menu().m_state == state && !menu().m_is_changing; }
bool plays() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
bool is_free() { return plays() && who() == samus() && samus()->on && !input_part().is_input_ignored(); }
void has(const char* item, float amount) { items().set(StringId(item), amount); }
float amount(const char* item) { return items().amount(StringId(item)); }
bool fires(const char* name) { return guns().in_use() && guns().in_use()->m_name == StringId(name); }
bool readied(const char* name) { return guns().uses_second() && fires(name); }
std::string beam() { return guns().m_gun->m_name.c_str(); }

// The one view has the lit button for what she fires, with this picture, beside the missiles; "": none.
bool view_has(const std::string& picture) {
    const std::vector<TouchPart> parts = g_one_view->parts({0, 0, 1280, 720});
    if (g_one_view->shown() != OneView::Shown::kHud || picture.empty()) return parts.size() == 1;
    const auto& all = menu().m_weapons;
    const auto lit = std::ranges::find_if(all, [](const BigMenuButton& each) { return &each == menu().m_chosen; });
    if (parts.size() != 2 || lit == all.end() || ("Icon_" + picture) != lit->m_badge->m_picture_name.c_str()) return false;
    const ViewRect &hud = parts[0].to, &from = parts[1].part, &to = parts[1].to;
    return from.y == 11 + 75 * int(lit - all.begin()) && from.x > parts[0].part.x + parts[0].part.width && to.x >= hud.x && to.y >= hud.y && to.y + to.height <= hud.y + hud.height && to.width < hud.width / 4;
}

const char *const kSupers = "ITEM_WEAPON_SUPER_MISSILE_CURRENT", *const kMissiles = "ITEM_WEAPON_MISSILE_CURRENT";
std::string main_beam, missiles;
float had_supers = 0, had_missiles = 0;

template <class T>
std::unique_ptr<T> stands_in(const char* name, const char* item) {
    auto gun = std::make_unique<T>();
    gun->m_name = StringId(name), gun->m_item = StringId(item), gun->m_entity = samus();
    return gun;
}

int flies(const char* actor) {
    const auto* const row = g_entity_store->kept().find(StringId(actor));
    return row ? int(std::ranges::count_if(row->value->rows, [](const auto& each) { return !each.at_rest; })) : 0;
}

// The buttons are pressed one after another, and then `then` waits for `until`.
struct Part {
    const char* name;
    std::vector<const char*> buttons;
    std::function<bool()> until;
    std::function<void()> then;
};

const std::vector<Part>& all_parts() {
    static uint32_t waited = 0;
    static const auto for_steps = [](uint32_t count) { return [count] { return ++waited > count ? (waited = 0, true) : false; }; };
    static const auto hold = [](const char* what, bool down) { return [what, down] { press(what, down); }; };
    static const std::vector<Part> parts{
        {"she plays", {}, is_free, [] {
             has("ITEM_MORPH_BALL", 0), has("ITEM_WEAPON_ICE_BEAM", 0), has("ITEM_WEAPON_GRAPPLE_BEAM", 0);
             main_beam = beam(), missiles = guns().m_seconds[0]->m_name.c_str();
             check(guns().m_seconds.size() == 2 && missiles == "Missile" && guns().m_seconds[1]->m_name == StringId("SuperMissile"), "her secondary guns are the missiles' and the Super Missiles'");
         }},
        {"without anything", {"ball", "key U", "switch_beam", "key F", "key G", "super_missile", "key O"}, for_steps(10), [] {
             check(who() == samus() && beam() == main_beam && !guns().uses_second() && is_free(), "without the items the buttons and the keys change nothing");
             check(view_has(""), "and as there is no beam to choose, none is shown");
         }},
        {"R2 without them", {}, for_steps(1), hold("super_missile", true)},
        {"nothing", {}, for_steps(10), [] { check(!guns().uses_second(), "and R2 held doesn't ready the missiles either"), press("super_missile", false), has("ITEM_MORPH_BALL", 1); }},
        {"L2", {"ball"}, for_steps(40), [] { check(who() == ball() && plays(), "L2: she is the ball"); }},
        {"L2 again", {"ball"}, for_steps(40), [] {
             check(who() == samus() && !action_has(*samus(), "Crouch"), "L2 once more: Samus, and she stands upright");
         }},
        {"U", {"key U"}, for_steps(40), [] { check(who() == ball(), "U on the keyboard: the ball"); }},
        {"U again", {"key U"}, for_steps(40), [] { check(who() == samus() && is_free(), "and U back"), has("ITEM_WEAPON_ICE_BEAM", 1); }},
        {"the stick's click", {"switch_beam"}, for_steps(5), [] { check(beam() == "IceBeam" && !guns().uses_second(), "a click of the right stick: the Ice Beam, " + beam()), check(view_has("IceBeam"), "which is seen beside the missiles"); }},
        {"the click again", {"switch_beam"}, for_steps(5), [] { check(beam() == main_beam, "and back to the main beam"), check(view_has(main_beam), "and it is seen"); }},
        {"F", {"key F"}, for_steps(5), [] { check(beam() == "IceBeam", "F: the Ice Beam"); }},
        {"F as the ball", {"ball"}, for_steps(40), [] { check(who() == ball(), "the ball"); }},
        {"in the ball", {"key F"}, for_steps(5), [] { check(beam() == main_beam && who() == ball(), "F as the ball: the main beam again, for when she stands"); }},
        {"up", {"ball"}, for_steps(40), [] {
             check(who() == samus(), "Samus");
             has("ITEM_WEAPON_SUPER_MISSILE_MAX", 5), has(kSupers, 5);
             press("super_missile", true);
         }},
        {"R2 held", {}, for_steps(5), [] {
             check(readied("SuperMissile"), "R2 held: the Super Missiles are ready");
             had_supers = amount(kSupers), had_missiles = amount(kMissiles);
         }},
        {"a shot", {"y"}, for_steps(10), [] {
             check(readied("SuperMissile") && amount(kSupers) == had_supers - 1 && amount(kMissiles) == had_missiles, "and the fire button takes one of them, and no missile");
             check(flies("supermissile") == 1 && flies("missile") == 0, "and it flies");
             press("super_missile", false);
         }},
        {"let go", {}, for_steps(5), [] { check(fires(main_beam.c_str()), "let go: the beam"), press("r", true); }},
        {"R1", {}, for_steps(5), [] { check(readied("Missile"), "R1 held: the missiles, as ever"), check(view_has("Missile"), "they are seen where the beam was"), press("super_missile", true); }},
        {"both", {}, for_steps(5), [] { check(readied("SuperMissile"), "R2 too: the Super Missiles"), press("super_missile", false); }},
        {"R1 alone", {}, for_steps(5), [] { check(readied("Missile"), "and R1 alone again: the missiles"), press("r", false), press("key O", true); }},
        {"O", {}, for_steps(5), [] { check(readied("SuperMissile"), "O on the keyboard, held: the Super Missiles"), press("key O", false); }},
        {"nothing held", {}, for_steps(5), [] {
             check(fires(main_beam.c_str()) && guns().m_second->m_name == StringId("Missile"), "and let go: the beam, and the missiles for R");
             if (guns().m_groups.size() < 3) guns().m_groups.resize(3);
             guns().m_groups[2].push_back(stands_in<CPowerBeamGun>("GrappleBeam", "ITEM_WEAPON_GRAPPLE_BEAM"));
         }},
        {"G without it", {"key G"}, for_steps(5), [] { check(beam() == main_beam, "G without the Grapple Beam: nothing"), has("ITEM_WEAPON_GRAPPLE_BEAM", 1); }},
        {"G", {"key G"}, for_steps(5), [] { check(beam() == "GrappleBeam", "G: the Grapple Beam"); }},
        {"from there", {"switch_beam"}, for_steps(5), [] { check(beam() == main_beam, "and the stick's click leads back to the main beam"); }},
        {"the whole map", {"map"}, for_steps(5), [] { check(g_map_view->is_open(), "the whole map is open"), press("ball", true); }},
        {"it closes", {"map"}, for_steps(20), [] { check(!g_map_view->is_open() && who() == samus(), "L2 pressed on the map does nothing once it is closed"), press("ball", false); }},
        {"the pause menu", {"start", "ball", "switch_beam"}, for_steps(10), [] { check(is_in(CIngameMenu::kPause) && who() == samus() && beam() == main_beam, "and nothing in the pause menu"); }},
        {"to play", {"b"}, for_steps(30), [] { check(is_free(), "she plays"), input_part().ignore_all(true, false); }},
        {"she is held still", {"ball", "switch_beam"}, for_steps(20), [] {
             check(who() == samus() && beam() == main_beam, "and nothing while she is to hear nothing");
             input_part().ignore_all(false, false);
         }},
        {"in the end", {"ball"}, for_steps(40), [] { check(who() == ball(), "then it works again"); }},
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
        if (!g_game->m_menu_of_play.get() || menu().m_is_changing) return;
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
    folder = std::filesystem::temp_directory_path() / ("msr-lower-screen-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");   // none of the ones on the desk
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
    constexpr int kChecks = 36;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
