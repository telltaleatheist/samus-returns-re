// The game itself, without a window, in the first level: its actors bring their scripts along, and Samus goes through the three tutorials there. In each place the script's function is called,
// the tutorial's part asks for its message, she does what it teaches by the stick and the buttons, the message is taken away, and as she leaves the place is gone for good. What scripts ask
// for that isn't ported is listed. The window with each message is there, as high as its text, with the player's own buttons in it. The dump is MSR_DUMP's; saves go into a folder made for this.
// Before, the title's menu is there; it is gone as the level is played, and made anew as the game goes back to the title at the end.
// With MSR_PICTURES, a folder, pictures are saved there, with the buttons of a made-up gamepad: message_1, message_2 and message_4, first_level as it begins, and title_again. The argument is the table of texts.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <utility>

#include "check.h"
#include "app/run_game.h"
#include "game/engine/game_object.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/draw.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/menus/main_menu.h"
#include "game/menus/menu_manager.h"
#include "game/menus/tutorial_window.h"
#include "game/reflection/class.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/text/button_signs.h"
#include "game/tunables/balance_file.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/tutorial_component.h"
#include "game/world/tutorial_message.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/input/button_names.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kEach = 120, kHangs = 260;
struct Tutorial {
    const char* trigger;
    const char* table;
    Vector2 from, block;                                   // where she is put, and the block in her way
};
constexpr Tutorial kTutorials[] = {{"TG_Tutorial_Missile", "TutorialMissile", {630, 2526.6f}, {700, 2400}},
                                   {"TG_Tutorial_Aiming", "TutorialAiming", {1700, 2326.6f}, {2200, 2800}},
                                   {"TG_Tutorial_Shoot", "TutorialMissileAiming", {3300, 3026.6f}, {3700, 3500}}};
constexpr uint32_t kBack = kPut + 3 * kEach + kHangs, kTitle = kBack + 200, kSteps = kTitle + 1;   // back to the title, and looked at there

int right = 0, wrong = 0;
std::string wrong_ones;
uint32_t step_now = 0;
std::map<std::string, int> begun;                          // the tutorials' functions
std::string runs = "no tutorial";                          // the one that runs now
std::map<std::string, std::string> failed;                 // each with Lua's words

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;
const char* const pictures = std::getenv("MSR_PICTURES");

void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    for (const auto pass : {kPassWorld, kPassTop}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) one.settings.changed = ~0u, renderer.draw(one.settings, one.draw);
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

// The window shows it: all of it, as high as its lines, and with the player's button for each action that it teaches.
void look_at_message(TutorialMessage message) {
    const TutorialWindow* const its = g_tutorial_window;
    if (!its || !its->m_text.get() || !its->m_window.get()) return check(false, "there is a window");
    const auto& there = its->m_window.get()->m_own;
    const std::u16string text = its->m_text.get()->laid_out();
    const uint32_t lines = its->m_text.get()->first_page_lines();
    bool named = std::none_of(text.begin(), text.end(), [](char16_t each) { return each >= 0x2600 && each < 0x2700; });
    for (const PlayerAction action : actions_taught(message))
        for (const ButtonLayout::Row& row : layout_in_use().rows)
            if (row.action == action)
                for (const uint64_t input : {kInputA, kInputB, kInputX, kInputY, kInputL, kInputR, kInputStickX})
                    if (row.inputs & input || (input == kInputStickX && row.inputs & (kInputStickXFull | kInputStickYFull))) named &= text.find(text::g_button_name(input)) != text.npos;
    std::printf("  message %d: %u lines\n", int(message), lines);
    const std::string which = "message " + std::to_string(int(message));
    check(its->m_message == message && there.m_enabled && there.m_color.a == 1, which + " is there");
    check(named, which + " names the player's buttons");
    constexpr float kTops[] = {0.845832f, 0.787499f, 0.729166f, 0.670833f};
    const auto is_on = [&](TutorialWindow::Piece piece) { const CSprite* const one = its->m_pieces[piece].get(); return one && one->m_own.m_enabled; };
    check(lines >= 1 && lines <= 4 && is_on(TutorialWindow::kLeft1) && is_on(TutorialWindow::kLeft2) == (lines > 1) && is_on(TutorialWindow::kRight4) == (lines > 3) &&
              its->m_pieces[TutorialWindow::kTopLeft].get()->m_own.m_position.y == kTops[lines - 1], which + " has a window as high as it is");
    if (message != TutorialMessage::kAimingHeld) save("message_" + std::to_string(int(message)));
}

void look_for_none(const std::string& after) {
    check(g_tutorial_window && !g_tutorial_window->m_is_there && !g_tutorial_window->m_window.get()->m_own.m_enabled, "after " + after + " the window goes");
}

// Stands before a script's function, which it goes on with: its name, then the function.
int counted(lua_State* L) {
    const std::string name = lua_tostring(L, lua_upvalueindex(1));
    ++begun[name];
    runs = name;
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_insert(L, 1);
    lua_call(L, lua_gettop(L) - 1, LUA_MULTRET);
    runs = "no tutorial";
    return lua_gettop(L);
}

bool count_calls(const char* table, const char* function) {
    lua_State* const L = lua::g_state;
    const std::string name = std::string(table) + "." + function;
    if (!script::find_function(L, name.c_str())) return false;
    lua_getfield(L, LUA_GLOBALSINDEX, table);
    lua_pushstring(L, name.c_str());
    lua_pushvalue(L, -3);
    lua_pushcclosure(L, counted, 2);
    lua_setfield(L, -2, function);
    lua_pop(L, 2);
    return true;
}

const CEntity* actor(const char* name) {
    for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
        if (const CEntity* const each = handle.get(); each && each->name == StringId(name)) return each;
    return nullptr;
}

CTutorialComponent* tutorial_of(const Tutorial& its) {
    for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors)
        if (const CEntity* const each = handle.get())
            for (CComponent* const part : each->parts)
                if (auto* const found = dynamic_cast<CTutorialComponent*>(part); found && found->m_trigger == its.trigger) return found;
    return nullptr;
}

Block* block_at(const Vector2& at) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& each : group->m_blocks)
            if (each.m_at.x == at.x && each.m_at.y == at.y) return &each;
    return nullptr;
}

void look_around() {
    int with = 0, loaded = 0;
    for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors) {
        const CScriptComponent* const its = handle.get() ? script_of(*handle.get()) : nullptr;
        if (!its || !*its->m_name.c_str()) continue;
        ++with;
        lua_getfield(lua::g_state, LUA_GLOBALSINDEX, its->m_name.c_str());
        loaded += lua_istable(lua::g_state, -1);
        lua_pop(lua::g_state, 1);
    }
    std::printf("  %d actors with a script of their own\n", with);
    check(with && loaded == with, "the actors' scripts are there");
    for (const Tutorial& each : kTutorials)
        check(actor(each.trigger) && tutorial_of(each) && block_at(each.block) && count_calls(each.table, "OnEnter") && count_calls(each.table, "OnExit"), std::string(each.table) + " has its two functions, its part and a block");
    check(begun.empty(), "none of them was called yet");
}

const CLowerScreenMenu* titles_menu() { return static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get()); }

void next(uint32_t step, CEntity& samus) {
    static Vector3 start;
    static EntityHandle its_entity, its_trigger;
    static CTutorialComponent* part;
    static uint32_t hung = 0;
    if (step == 0) {
        start = samus.place.place(), look_around();
        if (pictures) g_renderer = &keeper;
        check(!titles_menu() && !g_menus->m_root->find(String("MainMenuRoot")), "the title's menu is gone in the level");
        save("first_level");
    }
    const uint32_t which = std::min(step / kEach, 2u), n = step - which * kEach;
    const Tutorial& now = kTutorials[which];
    const std::string table = now.table;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    Block* const block = block_at(now.block);
    if (!input || !block) return;
    const auto push = [&](std::initializer_list<uint64_t> keys, float by) { for (const uint64_t key : keys) input->m_listener.take({key, InputEvent::kHeld, 0.0f, by}); };
    const auto press = [&](uint64_t key, uint32_t first, uint32_t last, uint32_t at) {
        if (at >= first && at <= last) input->m_listener.take({key, at == first ? InputEvent::kPressed : at < last ? InputEvent::kHeld : InputEvent::kReleased, 0.0f, 1.0f});
    };
    const auto is_done = [&](const char* how) { check(part->m_done == part->m_done_at && g_tutorial_message == TutorialMessage::kNone && its_trigger.get(), table + ": " + how + ", which counts, and the message is gone"); };
    const auto leaves = [&](uint32_t at) {
        if (at == 0) samus.put_at(start);
        if (at != 10) return;
        bool kept = false;
        const StringId name(which == 0 ? "entity_tutorial_missile_done" : "entity_tutorial_aiming_done");   // the last two share it, as nothing gives the last its own in a level
        check(begun[table + ".OnExit"] == 1 && !its_entity.get() && !its_trigger.get() && g_game->m_board.get(section_of_level(), name, &kept) && kept, table + ".OnExit was called once, and the place is gone for good");
        check(!g_level_blocks->m_listener, "nobody hears of blocks any more");
    };
    if (n == 0) {
        part = tutorial_of(now);
        if (!part) return check(false, table + " is there");
        for (const EntityHandle& handle : static_cast<const Scenario*>(game_entities().m_scenario)->m_actors) {
            if (handle.get() == part->entity) its_entity = handle;
            if (handle.get() == actor(now.trigger)) its_trigger = handle;
        }
        if (which == 2) g_level_blocks->set_state(*block, BlockState::kBroken, true);   // a missile opens that way in play
        samus.put_at({now.from.x, now.from.y, start.z});
    }
    if (which < 2) {
        if (n == 20) {
            check(begun[table + ".OnEnter"] == 1 && part->m_is_inside && part->m_done == 0, table + ".OnEnter was called once, and the tutorial has begun");
            check(g_tutorial_message == (which == 0 ? TutorialMessage::kMissile : TutorialMessage::kAiming), "it asks for its message");
            check(block->m_state != BlockState::kBroken, "a block is in her way");
        }
        if (n == (which == 0 ? 31u : 29u)) look_at_message(which == 0 ? TutorialMessage::kMissile : TutorialMessage::kAiming);
        if (which == 1 && n == 55) look_at_message(TutorialMessage::kAimingHeld);
        if (n == 99) look_for_none(table);
        if (n > 4 && n < 8) push({kInputStickX}, 1);
        if (which == 0) press(kInputR, 22, 45, n), press(kInputY, 32, 34, n);
        else {
            press(kInputL, 30, 70, n), press(kInputY, 60, 62, n);
            if (n > 31 && n < 70) push({kInputStickX, kInputStickXFull, kInputStickY, kInputStickYFull}, 0x1.6a09e6p-1f);
            if (n == 45) check(g_tutorial_message == TutorialMessage::kAimingHeld && part->m_done == 0, "while she aims it asks for the next");
        }
        if (n == 90) check(block->m_state == BlockState::kBroken, "she breaks it"), is_done("she broke a block");
        if (n >= 100) leaves(n - 100);
        return;
    }
    const auto* const movement = dynamic_cast<const CSamusMovement*>(samus.way(Way::kMovement));
    const bool hangs = movement && movement->m_moves_as == MovesAs::kHangs;
    if (!hung) {
        push({kInputStickX}, 1), press(kInputB, 20, 42, n);
        if (hangs) hung = n;
        if (n == 90) check(false, "she hangs from the edge");
        return;
    }
    const uint32_t since = n - hung;
    if (since == 120) check(begun[table + ".OnEnter"] == 1 && part->m_is_inside && hangs && g_tutorial_message == TutorialMessage::kNone, table + ".OnEnter was called once, and nothing is said while she hangs there for a short time");
    if (since == 160) check(hangs && part->m_done == 0 && g_tutorial_message == TutorialMessage::kMissileAiming, "after five seconds it asks for its message");
    if (since == 164) look_at_message(TutorialMessage::kMissileAiming);
    if (since == 204) look_for_none(table);
    press(kInputL, 165, 200, since);
    if (since > 166 && since < 200) push({kInputStickX, kInputStickXFull}, -0x1.6a09e6p-1f), push({kInputStickY, kInputStickYFull}, 0x1.6a09e6p-1f);
    if (since == 195) check(hangs, "she still hangs"), is_done("she aimed freely");
    if (since >= 205) leaves(since - 205);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    step_now = frame;
    keeper.told.clear();
    if (frame == kAsk) {
        check(titles_menu() && titles_menu()->m_came_from == CLowerScreenMenu::kFromNone, "the title has its menu");
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame == kBack) {
        check(g_tutorial_window, "the level has its menu until it is left");
        game.ask_for_mode(String("MAINMENU"));
    }
    if (frame == kTitle) {
        const CLowerScreenMenu* const menu = titles_menu();
        check(menu && menu->m_came_from == CLowerScreenMenu::kFromAMode && menu->m_own.m_enabled && g_menus->m_root->find(String("MainMenuRoot")) == menu, "back at the title its menu is made anew");
        check(!g_tutorial_window && !game.m_scenario_is_loading, "and the level's is gone");
        save("title_again");
    }
    if (CEntity* const samus = frame >= kPut && frame < kBack ? game_entities().m_player.get() : nullptr) next(frame - kPut, *samus);
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int count, char** arguments) {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-scripts-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    script::on_report = [](const script::Report& report) {
        std::printf("  step %u, %s: ", step_now, runs.c_str());
        if (report.kind == script::Report::kNotPorted) std::printf("asks for %s, 0x%06X, which isn't ported\n", report.name.c_str(), report.address);
        else std::printf("%s %s: %s\n", report.kind == script::Report::kLoadFailed ? "can't load" : "an error in", report.name.c_str(), report.detail.c_str()), failed[report.name] = report.detail, runs = "no tutorial";
    };
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc pad;
        SDL_INIT_INTERFACE(&pad);
        pad.type = SDL_JOYSTICK_TYPE_GAMEPAD, pad.naxes = SDL_GAMEPAD_AXIS_COUNT, pad.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        pad.vendor_id = 0x045E, pad.product_id = 0x028E;
        if (pictures) {
            SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
            if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !SDL_AttachVirtualJoystick(&pad) || !input.start()) return 1;
        }
        Strings strings;
        if (count < 2 || !strings.load(arguments[1])) return std::fprintf(stderr, "the table of texts can't be read\n"), 1;
        text::g_button_name = [&](uint64_t button) {
            const std::string name = button_name(button, ControlSettings{}, input.playing(), strings);
            return std::u16string(name.begin(), name.end());
        };
        MadeUpInput looks{{}};
        run_game(kSteps, input, *files, nullptr, &looks);
    }
    script::on_report = {};
    text::g_button_name = {};
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 47;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
