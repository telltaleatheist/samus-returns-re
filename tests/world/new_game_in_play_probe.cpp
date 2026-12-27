// A new game by buttons alone: a made-up gamepad's A leads from the title to an empty file, through the story's ten pages and into the first level, and the stick has Samus walk there.
// Nothing is asked for by the test. Nothing is written into the folder for saves, either. The dump is MSR_DUMP's; that folder is made for this.
// With MSR_PICTURES, a folder, a picture is saved there as the first level is there: new_game.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <set>
#include <string>

#include "check.h"
#include "app/run_game.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/menus/main_menu.h"
#include "game/reflection/class.h"
#include "game/tunables/balance_file.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSteps = 1400, kEvery = 8, kSettles = 60, kWalks = 40;

int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::set<int32_t> seen;                 // the menu's states
std::set<int32_t> pages;                // the story's
uint32_t level_since = 0;
float x_before = 0;
const char* const pictures = std::getenv("MSR_PICTURES");

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) std::fprintf(stderr, "WRONG: %s\n", what.c_str());
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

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

void at_step(uint32_t frame) {
    keeper.told.clear();
    const GameObject& game = *g_game;
    const bool in_level = game.m_mode && game.m_mode->m_name == "INGAME";
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), !in_level && frame % kEvery == 0);
    if (const auto* const menu = static_cast<const CLowerScreenMenu*>(static_cast<const MainMenuMode*>(g_game->find_mode(String("MAINMENU")))->m_menu.get())) {
        if (seen.insert(menu->m_state).second) std::printf("  step %u: the menu is in state %d\n", frame, menu->m_state);
        if (menu->m_state == 35) pages.insert(menu->m_page);
    }
    const CEntity* const samus = in_level && !game.m_scenario_is_loading ? game_entities().m_player.get() : nullptr;
    if (!samus) return SDL_UpdateJoysticks();
    if (!level_since) {
        level_since = frame;
        std::printf("  step %u: in the level\n", frame);
        check(seen.contains(12) && seen.contains(13) && seen.contains(14) && seen.contains(35) && pages.size() == 10, "A leads from the title to the files, the empty one and through the story's ten pages");
        check(game_entities().m_scenario && std::string(game.m_level.c_str()) == "c10_samus" && std::string(game.m_scenario.c_str()) == "s000_surface", "the first level is there");
        check(std::string(game.m_profile.c_str()) == "profile0", "it is the first file's game");
    }
    const uint32_t since = frame - level_since;
    if (since == kSettles - 1 && pictures) g_renderer = &keeper;
    if (since == kSettles) {
        save("new_game");
        x_before = samus->place.place().x;
        std::printf("  Samus is at %.1f %.1f\n", double(x_before), double(samus->place.place().y));
    }
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, since > kSettles && since <= kSettles + kWalks ? SDL_JOYSTICK_AXIS_MAX : 0);
    if (since == kSettles + kWalks) {
        std::printf("  and then at %.1f %.1f\n", double(samus->place.place().x), double(samus->place.place().y));
        check(samus->place.place().x > x_before + 100, "she walks to the right by the stick");
    }
    SDL_UpdateJoysticks();
}

}  // namespace

// The run asks this one each step what is pressed: here it presses by what it sees.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-new-game-" + std::to_string(std::random_device()()));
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
        MadeUpInput presses{{}};
        run_game(kSteps, input, *files, nullptr, &presses);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    check(std::filesystem::is_empty(folder), "nothing is written for a save");
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 5;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%d right, %d wrong\n", right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
