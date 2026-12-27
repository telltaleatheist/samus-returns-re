// A new game by buttons alone: a made-up gamepad's A leads from the title to an empty file, through the story's ten pages and into the first level, whose own scripts run to their ends, its cutscene
// passed over; then the stick has Samus walk there, and back onto her ship, which fills up her energy and missiles.
// Nothing is asked for by the test. The new game is saved, and again at the ship, into a folder of the test's own. The dump is MSR_DUMP's; that folder is made for this.
// With MSR_PICTURES, a folder, pictures are saved there: new_game, as the first level is there, and ship_use, as the ship fills her up.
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
#include "game/data/file_reader.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/menus/file_summary.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/main_menu.h"
#include "game/reflection/class.h"
#include "game/tunables/balance_file.h"
#include "game/script/report.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/ship_recharge_component.h"
#include "game/world/smart_object.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSteps = 1400, kEvery = 8, kSettles = 60, kWalks = 18, kUses = 400;

int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::set<int32_t> seen;                 // the menu's states
std::set<int32_t> pages;                // the story's
uint32_t level_since = 0;
int failed = 0, waits_for_cutscene = 0;    // scripts' calls that ended with an error or weren't made; steps in the level while a cutscene plays
float x_before = 0;
std::set<uint32_t> used;                // the states that the ship's usable part was in since she came back
uint32_t filled_since = 0, over_since = 0;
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

// The answer to the ship's question, as the message menu that asks it isn't ported.
struct Answers : CShipRechargeComponent {
    static constexpr auto kAsks = &Answers::ask_to_save;
    static constexpr auto kYes = &Answers::was_accepted;
};

// With too little of all she walks back onto the ship, is brought to its middle and filled up, and walks off again. The stick is let go there, and nothing else is pressed.
void use_ship(const CEntity& samus, uint32_t since) {
    static const StringId kMost("ITEM_WEAPON_MISSILE_MAX"), kNow("ITEM_WEAPON_MISSILE_CURRENT");
    CEntity* const ship = game_entities().m_scenario->find(StringId("LE_SamusShip"));
    const auto* const top = ship ? dynamic_cast<const CWeightActivatedPlatformSmartObjectComponent*>(ship->part(StringId("SMARTOBJECT"))) : nullptr;
    auto* const usable = ship ? dynamic_cast<CShipRechargeComponent*>(ship->part(StringId("USABLE"))) : nullptr;
    auto* const life = life_of(samus);
    auto* const items = dynamic_cast<CInventoryComponent*>(samus.way(Way::kInventory));
    if (!top || !usable || !life || !items) return check(false, "the ship and all of hers is there");
    if (since == 1) life->set_life(30, true), items->set(kNow, 3);
    const float x = samus.place.place().x, to = ship->place.place().x;
    used.insert(usable->state());
    const bool is_full = life->life() == life->most() && items->amount(kNow) == items->amount(kMost);
    if (!filled_since && is_full) {
        filled_since = since;
        std::printf("  %u steps after she turned round: energy %g of %g, missiles %g of %g\n", since, double(life->life()), double(life->most()), double(items->amount(kNow)), double(items->amount(kMost)));
        check(usable->state() == CUsableComponent::kIsUsed && top->state() == top->kIsDown && std::fabs(x - to) < 1, "the ship fills her up as she stands in its middle, on the top that went down");
    }
    if (filled_since && since == filled_since + 20) save("ship_use");
    if (filled_since && since == filled_since + 25) {
        (usable->*Answers::kAsks)(), (usable->*Answers::kYes)();
        check(saving().is_going_on() && usable->state() == CUsableComponent::kIsUsed, "the ship is told to save, and she waits in it");
    }
    if (filled_since && !over_since && usable->state() == CUsableComponent::kIdle) {
        over_since = since;
        check(is_full && used.contains(CUsableComponent::kPrepares) && used.contains(CUsableComponent::kBegins) && used.contains(CUsableComponent::kEnds), "the use goes from its beginning to its end");
        std::printf("  over after %u steps\n", since);
    }
    static bool is_there = false;
    is_there |= std::fabs(x - to) < 60;
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, over_since ? SDL_JOYSTICK_AXIS_MAX : is_there || since < 10 ? 0 : SDL_JOYSTICK_AXIS_MIN);
    if (since == kUses) check(over_since && top->state() == top->kIsUp && x > to + 100, "she walks off, and the ship's top comes up");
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
    waits_for_cutscene += cutscene_is_playing();
    if (since == kSettles) {
        save("new_game");
        const auto* const input = static_cast<const CInputComponent*>(samus->way(Way::kInput));
        const auto& marks = g_game->m_board.section(StringId("PlayedCutscenes").hash()).values.entries();
        const auto played = std::count_if(marks.begin(), marks.end(), [](const auto& each) { return each.kind == 'b'; });   // its own id is there too
        check(!cutscene_is_playing() && waits_for_cutscene <= 1 && played == 4, "the cutscene's four takes are passed over at once: " + std::to_string(waits_for_cutscene) + " steps, " + std::to_string(played));
        check(input && !input->m_ignores_all && !input->m_is_deaf, "her input is on again");
        check(!failed, "each function of a script ended without an error");
        x_before = samus->place.place().x;
        std::printf("  Samus is at %.1f %.1f\n", double(x_before), double(samus->place.place().y));
    }
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTX, since > kSettles && since <= kSettles + kWalks ? SDL_JOYSTICK_AXIS_MAX : 0);
    if (since == kSettles + kWalks) {
        std::printf("  and then at %.1f %.1f\n", double(samus->place.place().x), double(samus->place.place().y));
        check(samus->place.place().x > x_before + 100, "she walks to the right by the stick");
        const auto* const menu = static_cast<const CIngameMenu*>(game.m_menu_of_play.get());
        check(menu && menu->m_state == CIngameMenu::kPlay && menu->m_energy.m_shown == 99, "and the HUD has come, with her energy");
    }
    if (since > kSettles + kWalks && since <= kSettles + kWalks + kUses) use_ship(*samus, since - kSettles - kWalks);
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
        script::on_report = [](const script::Report& report) {
            if (report.kind != script::Report::kCallFailed && report.kind != script::Report::kBadArguments) return;
            ++failed;
            std::printf("  a script failed: %s %s\n", report.name.c_str(), report.detail.c_str());
        };
        saving().keep_in(saves.get());
        MadeUpInput presses{{}};
        run_game(kSteps, input, *files, nullptr, &presses);
        script::on_report = {};
        {
            Blackboard kept, of_profile;
            const auto read = [](const std::vector<uint8_t>& bytes) {
                Blackboard scratch;
                data::FileReader from(bytes);
                return scratch.read(from);
            };
            std::vector<std::string> names;
            for (const auto& each : std::filesystem::directory_iterator(folder / "profile0"))
                if (each.path().filename() != file::SaveKeeper::kProof) names.push_back(each.path().filename().string());
            file::SaveKeeper::Files written;
            bool damaged = false;
            int32_t version = 0;
            check(file::SaveKeeper(*saves, read).read("profile0", names, &written, &damaged) == file::SaveKeeper::Which::kLast && written.size() > 1, "the game is saved, and can be read");
            for (const auto& [name, bytes] : written) {
                data::FileReader from(bytes);
                (name == "pkprfl.bmssv" ? of_profile : kept).read(from);
            }
            check(kept.has_section(StringId("PLAYER").hash()) && of_profile.get(StringId("GAME").hash(), StringId("CreatedBuildVersionNumber"), &version) && version, "the save has what is kept of her, and the profile what is kept of the game");
            FileSummary shown;
            check(summarize(of_profile, kept, shown) && shown.m_energy > 0, "the title would show it");
            check(std::filesystem::is_directory(folder / "profile0.before") && std::distance(std::filesystem::directory_iterator(folder), {}) == 2, "the save at the ship and the new game's are there, and nothing beside them");
            String start("");
            check(kept.get(StringId("PLAYER").hash(), StringId("StartPoint"), &start) && start == "ST_SamusShip", "the last is the ship's");
        }
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 17;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != kChecks || wrong) std::fprintf(stderr, "%d right, %d wrong\n", right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
