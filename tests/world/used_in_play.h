// The game itself, without a window, with Samus played by its buttons and stick: what the tests share that have her use a thing. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
// The dump is MSR_DUMP's; saves go into a folder made for this.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/engine/fades.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/input/inputs.h"
#include "game/menus/ingame_menu.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/samus_movement.h"
#include "game/world/smart_object.h"
#include "game/world/scenario.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

#ifndef FIRST_STEP_OF_PARTS                          // of a test that looks at the level's own beginning: from its first step
#define FIRST_STEP_OF_PARTS 200
#endif
constexpr uint32_t kAsk = 60, kPut = FIRST_STEP_OF_PARTS;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

std::string actions_of(const CEntity& one) {
    std::string all;
    if (const CAnimationComponent* const its = animation_of(one); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

const char* const pictures = std::getenv("MSR_PICTURES");

struct Told {
    std::optional<gfx::ScreenClear> clear;           // or one of the others
    gfx::DrawSettings settings;
    gfx::Draw draw;
    std::optional<gfx::PictureCopy> copy;            // or a copy
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({{}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({what, {}, {}}); }
    bool copy_picture(const gfx::PictureCopy& what) override {
        told.push_back({{}, {}, {}, what});
        return true;
    }
} keeper;

// The level with the menus over it, and below it the touch screen.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    for (const auto pass : {kPassTop, kPassTouch}) g_frame_drawing->m_scene->m_passes[pass]->draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    static const gfx::GraphicsCard::Picture touch = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kBottomLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture, touch);
        for (const bool below : {false, true}) renderer.clear({below, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            if (one.copy) {
                if (!renderer.copy_picture(*one.copy)) check(false, "a picture is copied");
                continue;
            }
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    for (const auto& [from, which] : {std::pair{picture, ""}, std::pair{touch, "_touch"}}) {
        gfx::Image out;
        if (!card->read(from, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + which + ".png")) check(false, "a picture is saved");
    }
}

CEntity& who() { return *game_entities().m_player.get(); }
Vector3 at() { return who().place.place(); }

// What a player does with the stick and the jump button. As the console's input tells it: pressed, held, and released once it is let go.
Vector2 stick{0, 0};
[[maybe_unused]] void push(float x, float y) { stick = {x, y}; }
void send_stick() {
    static Vector2 before{0, 0};
    auto& to = dynamic_cast<CInputComponent*>(who().way(Way::kInput))->m_listener;
    const auto send = [&to](std::initializer_list<uint64_t> keys, float now, float was) {
        for (const uint64_t key : keys) {
            if (now != 0 && was == 0) to.take({key, InputEvent::kPressed, 0.0f, now});
            if (now != 0) to.take({key, InputEvent::kHeld, 0.0f, now});
            if (now == 0 && was != 0) to.take({key, InputEvent::kReleased, 0.0f, 0.0f});
        }
    };
    send({kInputStickX, kInputStickXFull}, stick.x, before.x);
    send({kInputStickY, kInputStickYFull}, stick.y, before.y);
    before = std::exchange(stick, {0, 0});
}
CEntity* one_called(const char* name) {
    CEntity* const its = game_entities().find(StringId(name), 0xFF);
    return its && !its->is_going ? its : nullptr;
}
[[maybe_unused]] float has(const char* item) { return static_cast<const CInventoryComponent*>(who().way(Way::kInventory))->amount(StringId(item)); }
CLifeComponent& life() { return *dynamic_cast<CLifeComponent*>(who().way(Way::kLife)); }
void put(Vector3 to, float facing = 1) { who().put_at(ground_under(who(), to)), who().place.take_angles({0, facing * 1.5707964f, 0}); }

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
[[maybe_unused]] std::string kept_start() {
    String start("");
    g_game->m_checkpoint_board.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start);
    return start.c_str();
}
void enter(const char* start) { g_game->ask_for_scenario(String("c10_samus"), String("s000_surface"), String(start), StringId("samus"), 0, String(""), String("")); }

SDL_Joystick* pad = nullptr;
[[maybe_unused]] void press_a(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), on);
    SDL_UpdateJoysticks();
}
[[maybe_unused]] void press_b(bool on) {
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[1][0]), on);
    SDL_UpdateJoysticks();
}

// What became of the lock of the HUD's panels: which of the four stay lit each time that it changed, and "-" as it was over. It has to be over again wherever START is to open the pause menu.
std::string locks;
void look_at_lock() {
    static std::string before = "-";
    const LitPanels& lit = menu().m_stay_lit;
    std::string now = "-";
    if (menu().m_is_locked) now = {char('0' + lit.upper), char('0' + lit.lower), char('0' + lit.side), char('0' + lit.map)};
    if (now != before) locks += (locks.empty() ? "" : " ") + now;
    before = now;
}
// Since it was asked last.
[[maybe_unused]] std::string locks_seen() { return std::exchange(locks, {}); }

struct Part {
    const char* name;
    uint32_t most;
    bool (*step)(uint32_t since);
};

// The test's own: what she does, one after another, and what is seen to in each step.
const std::vector<Part>& parts();
void each_step();

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        enter("StartPoint0");
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get()) return;
    look_at_lock();
    each_step();
    static size_t now = 0;
    static uint32_t began = kPut;
    if (now == parts().size()) return;
    const Part& part = parts()[now];
    if (std::getenv("MSR_TRACE") && (frame - began) % 10 == 0)
        std::printf("%u %s %u: %s %.1f %.1f %s energy %.0f\n", frame, part.name, frame - began, std::to_string(menu().m_state).c_str(), double(at().x), double(at().y), actions_of(who()).c_str(), double(life().m_life));
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    send_stick();
    if (!over) return;
    if (std::getenv("MSR_TRACE")) std::printf("%u %s is over, locks so far: %s\n", frame, part.name, locks.c_str());
    ++now, began = frame + 1;
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int play(const std::string& name, uint32_t steps, int checks) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-" + name + "-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        saving().keep_in(saves.get());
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
        MadeUpInput looks{{}};
        run_game(steps, input, *files, nullptr, &looks);
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != checks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == checks && !wrong ? 0 : 1;
}
