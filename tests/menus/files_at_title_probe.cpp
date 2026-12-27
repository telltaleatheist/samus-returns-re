// What the title shows of the saves in a folder of the test's own: one that is damaged, one whose last is damaged and the one before whole, and one from the console, without our proof.
// Then a made-up gamepad's A is pressed on the damaged one: no new game may begin over it, and nothing in the folder may change. The second is opened, and damaged while its screen is on: Continue
// leads back to the files, which show it so. The third is opened, and another save takes its place: the same, with that one's energy. The dump is MSR_DUMP's.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>

#include "app/run_game.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/saving.h"
#include "game/file/pack_manager.h"
#include "game/file/save_keeper.h"
#include "game/menus/file_summary.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/reflection/class.h"
#include "game/tunables/balance_file.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSteps = 1200, kEvery = 8, kOnDamaged = 100;
int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
std::set<int32_t> seen;
bool looked = false;
std::filesystem::path folder;
std::map<std::string, std::string> before;
uint32_t looked_at = 0;
uint32_t opened = 0, came_back = 0;     // how many files were opened, and led back

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) std::fprintf(stderr, "WRONG: %s\n", what.c_str());
}

void write_save(const char* profile, float energy) {
    Blackboard settings, save;
    settings.set_file(String("pkprfl"), String(".bmssv")), save.set_file(String("common"), String(".bmssv"));
    settings.set(StringId("SETTINGS").hash(), StringId("Difficulty"), int32_t{1});
    for (const char* const name : {"LevelID", "ScenarioID", "StartPoint"}) save.set(StringId("PLAYER").hash(), StringId(name), String("any"));
    save.set(StringId("PLAYER_INVENTORY").hash(), StringId("ITEM_CURRENT_LIFE"), energy);
    Blackboard* const boards[] = {&settings, &save};
    saving().ask(String(profile), boards, {});
    saving().finish();
    saving().tell();
}

void damage(const std::filesystem::path& file) {
    std::fstream at(file, std::ios::in | std::ios::out | std::ios::binary);
    at.seekg(-1, std::ios::end);
    const char last = char(at.get());
    at.seekp(-1, std::ios::end);
    at.put(char(last ^ 1));
}

std::map<std::string, std::string> all_in(const std::filesystem::path& folder) {
    std::map<std::string, std::string> found;
    for (const auto& each : std::filesystem::recursive_directory_iterator(folder)) {
        if (!each.is_regular_file()) continue;
        std::ifstream from(each.path(), std::ios::binary);
        found[each.path().string()] = std::string(std::istreambuf_iterator<char>(from), {});
    }
    return found;
}

// With a file's screen on, what is in the folder changes; then Continue is pressed, and the files must be there again. One press each time the menu has rested for a while.
void open_the_others(CLowerScreenMenu& menu, const FileSummary* files) {
    static const int accept = gamepad_source(ControlSettings{}.buttons[0][0]);
    static uint32_t rests = 0;
    for (const int button : {accept, int(SDL_GAMEPAD_BUTTON_DPAD_DOWN)}) SDL_SetJoystickVirtualButton(pad, button, false);
    rests = menu.m_is_changing ? 0 : rests + 1;
    if (came_back == 2 || rests < 20) return;
    rests = 0;
    const uint32_t now = came_back + 1;                       // the file that is seen to
    if (menu.m_state == 13 && opened == now) {
        ++came_back;
        const CLabel& text = *menu.m_slots[now].m_new_game.get();
        if (now == 1) check(!files[1].m_is_there && files[1].m_is_damaged && text.m_own.m_enabled && text.m_text == g_damaged_save_text, "the second, damaged since, says so");
        else check(files[2].m_is_there && files[2].m_energy == 450 && !text.m_own.m_enabled, "the third shows the save that took its place");
        return;
    }
    if (menu.m_state == 18 && opened != now) {
        opened = now;
        if (now == 1) damage(folder / "profile1.before" / "common.bmssv");
        else std::filesystem::remove_all(folder / "profile2"), write_save("profile2", 450);
    }
    SDL_SetJoystickVirtualButton(pad, menu.m_state == 13 && menu.m_chosen_slot != &menu.m_slots[now] ? int(SDL_GAMEPAD_BUTTON_DPAD_DOWN) : accept, true);
}

void at_step(uint32_t frame) {
    const bool on_damaged = !looked || frame < looked_at + kOnDamaged;
    if (on_damaged) SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[0][0]), frame % kEvery == 0);
    SDL_UpdateJoysticks();
    auto* const mode = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")));
    auto* const menu = mode ? static_cast<CLowerScreenMenu*>(mode->m_menu.get()) : nullptr;
    if (!menu) return;
    if (seen.insert(menu->m_state).second) std::printf("  step %u: the menu is in state %d\n", frame, menu->m_state);
    if (looked && frame == looked_at + kOnDamaged) check(!seen.contains(14) && !seen.contains(18) && all_in(folder) == before, "A on the damaged one begins no new game, and nothing in the folder is changed");
    if (!on_damaged) return open_the_others(*menu, mode->m_files);
    if (looked || menu->m_state != 13 || menu->m_is_changing) return;
    looked = true, looked_at = frame;
    const FileSummary* const files = mode->m_files;
    check(!files[0].m_is_there && files[0].m_is_damaged, "the first is damaged");
    check(files[1].m_is_there && !files[1].m_is_damaged && files[1].m_energy == 150, "the second shows the save before its damaged one, which going on would take");
    check(files[2].m_is_there && !files[2].m_is_damaged && files[2].m_energy == 350 && files[2].m_difficulty == 1, "the third, without a proof, is shown too");
    const auto text_of = [menu](uint32_t i) { return menu->m_slots[i].m_new_game.get(); };
    check(text_of(0) && text_of(0)->m_own.m_enabled && text_of(0)->m_text == g_damaged_save_text, "the first says that it is damaged");
    check(text_of(1) && !text_of(1)->m_own.m_enabled && text_of(2) && !text_of(2)->m_own.m_enabled, "the others don't offer a new game");
    check(menu->m_chosen_slot == &menu->m_slots[0], "the first is the chosen one");
}

}  // namespace

msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    folder = std::filesystem::temp_directory_path() / ("msr-files-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        saving().keep_in(saves.get());
        write_save("profile0", 50);
        write_save("profile1", 150), write_save("profile1", 250);
        write_save("profile2", 350);
        damage(folder / "profile0" / "common.bmssv"), damage(folder / "profile1" / "common.bmssv");
        std::filesystem::remove(folder / "profile2" / file::SaveKeeper::kProof);
        before = all_in(folder);
        g_damaged_save_text = u"made up";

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
        check(came_back == 2 && !seen.contains(34) && !seen.contains(14), "Continue led back to the files twice, and no game started");
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        SDL_DetachVirtualJoystick(id);
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 10;
    std::printf("%d right, %d wrong\n", right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
