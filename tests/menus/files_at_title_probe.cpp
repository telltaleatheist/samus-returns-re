// What the title shows of the saves in a folder of the test's own: one that is damaged, one whose last is damaged and the one before whole, and one from the console, without our proof.
// Then the damaged one is opened and erased, by a made-up gamepad and touches. The second is opened, and damaged while its screen is on: Continue
// leads back to the files, which show it so. The third is opened, and another save takes its place: the same, with that one's energy. Then it is copied onto
// the first, at first in a folder that can't be written to, and onto the second. The dump is MSR_DUMP's.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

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
#include "game/menus/sprite.h"
#include "game/reflection/class.h"
#include "game/tunables/balance_file.h"
#include "game/text/button_shapes.h"
#include "game/text/button_signs.h"
#include "game/text/fonts.h"
#include "platform/fs/storages.h"
#include "platform/gfx/texture_decoder.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kSteps = 2400, kEvery = 8, kTries = 40;
int right = 0, wrong = 0;
SDL_Joystick* pad = nullptr;
SDL_JoystickID pad_id = 0;
std::map<int32_t, int> visits;   // how often the menu came to rest in each state
std::map<std::string, std::string> before;   // what is in the folder
bool looked = false, failed = false, erased = false;
std::filesystem::path folder;
uint32_t copies = 0;                  // how often one was to be copied
uint32_t opened = 0, came_back = 0;   // the file that was opened last, and how often Continue led back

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

std::string with_new_name(std::string name) {
    for (const std::string folder : {"profile0.before", "profile0"}) {
        const size_t at = name.find("/" + folder + "/");
        if (at != std::string::npos) return name.replace(at + 9, 0, ".erased-1");
    }
    return name;
}

void keep_counts(const CLowerScreenMenu& menu, uint32_t frame) {
    static int32_t last = -1;
    if (menu.m_is_changing) return void(last = -1);
    if (menu.m_state == last) return;
    last = menu.m_state, ++visits[last];
    std::printf("  step %u: the menu is in state %d\n", frame, last);
}

void at_files(const MainMenuMode& mode, CLowerScreenMenu& menu) {
    const FileSummary* const files = mode.m_files;
    check(!files[0].m_is_there && files[0].m_is_damaged, "the first is damaged");
    check(files[1].m_is_there && !files[1].m_is_damaged && files[1].m_energy == 150, "the second shows the save before its damaged one, which going on would take");
    check(files[2].m_is_there && !files[2].m_is_damaged && files[2].m_energy == 350 && files[2].m_difficulty == 1, "the third, without a proof, is shown too");
    const auto text_of = [&menu](uint32_t i) { return menu.m_slots[i].m_new_game.get(); };
    check(text_of(0) && text_of(0)->m_own.m_enabled && text_of(0)->m_text == g_damaged_save_text, "the first says that it is damaged");
    check(text_of(1) && !text_of(1)->m_own.m_enabled && text_of(2) && !text_of(2)->m_own.m_enabled, "the others don't offer a new game");
    check(menu.m_chosen_slot == &menu.m_slots[0], "the first is the chosen one");
}

void touch(PcInput& input, const MenuButton& button, bool down) {
    const Vector2 at = button.m_base->on_stage().place_of_edge(Edge::kMiddle, Edge::kMiddle);
    input.touch(down, at.x * 320, at.y * 240);
}

// With a file's screen on, what is in the folder changes; then Continue is pressed, and the files must be there again. One press each time the menu has rested for a while.
// The files of one save, by the names in it.
std::map<std::string, std::string> save_in(const std::string& name) {
    std::map<std::string, std::string> its;
    if (!std::filesystem::is_directory(folder / name)) return its;
    for (const auto& [path, bytes] : all_in(folder / name)) its[path.substr((folder / name).string().size())] = bytes;
    return its;
}

void may_write(bool on) {
    std::filesystem::permissions(folder, std::filesystem::perms::owner_write, on ? std::filesystem::perm_options::add : std::filesystem::perm_options::remove);
}

void at_copy(CLowerScreenMenu& menu, const FileSummary* files, const std::map<std::string, std::string>& kept, const std::map<std::string, std::string>& second) {
    const CLabel &energy = *menu.m_slots[0].m_energy.get(), &text = *menu.m_slots[1].m_new_game.get();
    const auto source = save_in("profile2");
    if (copies == 1) {
        may_write(true);
        check(all_in(folder) == kept && !files[0].m_is_there && !energy.m_own.m_enabled && !visits.contains(38), "where nothing can be written, nothing is copied, and the menu goes on");
    } else if (copies == 2) {
        check(!source.empty() && save_in("profile0") == source && all_in(folder).size() == kept.size() + source.size(), "the third is copied onto the first, byte for byte, and all else is as it was");
        check(files[0].m_is_there && files[0].m_energy == 450 && energy.m_own.m_enabled && menu.m_chosen_slot == &menu.m_slots[0], "the first shows it, and is the chosen one");
    } else {
        check(visits[38] == 2 && save_in("profile1") == source && save_in("profile1.erased-1") == second, "over the damaged second it asks twice, and sets it aside");
        check(files[1].m_is_there && !files[1].m_is_damaged && files[1].m_energy == 450 && !text.m_own.m_enabled, "the second shows it");
        check(save_in("profile2") == source, "what was copied is as it was");
    }
}

// By buttons alone. One press each time the menu has rested for a while.
void copy_the_third(CLowerScreenMenu& menu, const FileSummary* files) {
    static const int accept = gamepad_source(ControlSettings{}.buttons[kA][0]), copy = gamepad_source(ControlSettings{}.buttons[kX][0]);
    static uint32_t rests = 0;
    static bool is_on_its_way = false;
    static std::map<std::string, std::string> kept, second;
    const int down = SDL_GAMEPAD_BUTTON_DPAD_DOWN, up = SDL_GAMEPAD_BUTTON_DPAD_UP;
    for (const int button : {accept, copy, down, up}) SDL_SetJoystickVirtualButton(pad, button, false);
    rests = menu.m_is_changing ? 0 : rests + 1;
    if (rests < 20 || copies == 3) return;
    rests = 0;
    if (menu.m_state == 13 && is_on_its_way) return is_on_its_way = false, ++copies, at_copy(menu, files, kept, second);
    const uint32_t to = copies == 2 ? 1 : 0;
    int press = accept;
    if (menu.m_state == 13 && menu.m_chosen_slot != &menu.m_slots[2]) press = down;
    else if (menu.m_state == 18) press = copy;
    else if (menu.m_state == 37 && menu.m154 != to) press = down;
    else if (menu.m_state == 38 && menu.m_chosen_big_button != &menu.m_big_buttons[0]) press = up;
    if (press == accept && menu.m_state == 37) {
        is_on_its_way = true;
        kept = all_in(folder), second = save_in("profile1");
        if (copies == 0) may_write(false);
    }
    SDL_SetJoystickVirtualButton(pad, press, true);
}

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

// A on the damaged file; there A, then a touch of the copying one, of which nothing comes; the erasing one, and Yes twice, but the folder can't be moved.
// Then the same by buttons alone, with No once before. X and Y are also pressed where they mean nothing. Then the others.
void at_step(uint32_t frame, PcInput& input) {
    auto* const mode = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")));
    auto* const menu = mode ? static_cast<CLowerScreenMenu*>(mode->m_menu.get()) : nullptr;
    if (menu) keep_counts(*menu, frame);
    const bool rests = menu && !menu->m_is_changing, in_file = rests && menu->m_state == 18, asks = rests && menu->m_state == 22;
    static uint32_t in_file_since = 0, touched_at = 0;
    if (!in_file) in_file_since = 0;
    else if (!in_file_since) in_file_since = frame;
    const uint32_t in_it = in_file ? frame - in_file_since : 0;
    const bool now = frame % kEvery == 0, by_buttons = visits[13] == 2, declines = by_buttons && visits[22] == 3,
               up = asks && !declines && menu->m_chosen_big_button == &menu->m_big_buttons[1], a = !up && (!menu || rests) && visits[13] < 3 && in_it < kTries;
    if (erased) {
        if (menu) came_back == 2 ? copy_the_third(*menu, mode->m_files) : open_the_others(*menu, mode->m_files);
        return SDL_UpdateJoysticks();
    }
    SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP, now && up);
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[kA][0]), now && a);
    const bool elsewhere = menu && menu->m_state != 18 && !(menu->m_is_changing && menu->m_next_state == 18);
    const bool means_nothing = elsewhere && frame % kEvery == kEvery / 2;
    static bool was_kept = false;
    if (elsewhere) was_kept |= menu->m_kept_input == kKeptCopy || menu->m_kept_input == kKeptErase;
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[kX][0]), means_nothing || (by_buttons && in_it == kTries));
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[kY][0]), means_nothing || (by_buttons && in_it == 2 * kTries));
    SDL_UpdateJoysticks();
    if (!menu) return;
    if (rests && menu->m_state == 13 && !looked) looked = true, at_files(*mode, *menu);
    const bool is_first = visits[13] == 1;   // of two times: at first the folder lets nothing be moved
    if (in_it == kTries && is_first) {
        const CLabel* const label = menu->m_slot_new_game.get();
        check(label->m_own.m_enabled && label->m_text == g_damaged_save_text && !menu->m_big_buttons[0].m_base->m_own.m_enabled, "its screen says so too, and has no large buttons");
        check(visits[18] == 1 && visits.size() <= 4, "A does nothing there");
        touch(input, menu->m_copy, true), touched_at = frame;
    }
    if (in_it == 2 * kTries) {
        std::filesystem::permissions(folder, std::filesystem::perms::owner_write, is_first ? std::filesystem::perm_options::remove : std::filesystem::perm_options::add);
        if (!by_buttons) touch(input, menu->m_erase, true), touched_at = frame;
    }
    if (touched_at && frame == touched_at + 3) input.touch(false, 0, 0);
    if (rests && menu->m_state == 13 && visits[13] == 2 && !failed) {
        failed = true;
        const CLabel* const label = menu->m_slots[0].m_new_game.get();
        check(visits[22] == 2 && mode->m_files[0].m_is_damaged && label->m_own.m_enabled && label->m_text == g_damaged_save_text, "where its folder can't be moved, it is still there, and says that it is damaged");
    }
    if (rests && menu->m_state == 13 && visits[13] == 3 && !erased) {
        erased = true;
        const CLabel* const label = menu->m_slots[0].m_new_game.get();
        check(!mode->m_files[0].m_is_there && !mode->m_files[0].m_is_damaged && label->m_own.m_enabled && label->m_text != g_damaged_save_text, "once erased it is empty, and offers a new game");
        check(mode->m_files[1].m_is_there && mode->m_files[2].m_is_there, "the others are as they were");
        check(!was_kept, "X and Y do nothing on the other screens, nor on the way to them");
        check(visits[22] == 5 && visits[18] == 3 && !visits.contains(36), "it was asked twice each time and once for No, and nothing is copied");
        std::map<std::string, std::string> wanted;
        for (const auto& [name, bytes] : before) wanted[with_new_name(name)] = bytes;
        check(all_in(folder) == wanted, "the damaged save and the one before it are set aside, and nothing else is changed");
    }
}

// The gamepad has the letters of an Xbox's; without it the keyboard plays.
std::u16string sign_of(uint64_t input, bool with_pad) {
    if (!with_pad) return u"[" + std::u16string(1, input == kInputA ? u'L' : u'K') + u"]";
    return input == kInputA ? u"B" : input == kInputB ? u"A" : input == kInputX ? u"Y" : input == kInputY ? u"X" : u"";
}

// The four shapes of a PlayStation gamepad: in every font, each its own picture, and nothing else of the texture is changed.
void look_at_shapes() {
    const auto pixels = [](const Texture& of) { return gfx::decode_texture(chip_texture_format(of.m_format), of.m_width, of.m_height, of.m_texels); };
    bool in_all = text::g_has_shapes;
    for (const char* const name : {"digital_small", "digital_medium", "digital_hefty", "digital_big"}) in_all &= text::g_fonts->get(0, name) && text::g_fonts->get(0, name)->has_shapes();
    check(in_all, "every font of the menus has the four shapes");
    const text::Font* const font = text::g_fonts->get(0, "digital_medium");
    if (!in_all) return;
    const Texture &ours = *font->texture(), &its = *font->file()->texture();
    const std::vector<uint8_t> now = pixels(ours), before = pixels(its);
    std::set<std::vector<uint8_t>> pictures;
    std::vector<bool> is_shape(size_t(ours.m_width) * ours.m_height);
    for (int each = 0; each < text::kShapeCount; ++each) {
        const auto& at = *font->glyph(font->glyph_of(char16_t(text::kShapes + each)));
        std::vector<uint8_t> picture;
        for (int y = 0; y < int(at.height); ++y)
            for (int x = 0; x < int(at.width); ++x) {
                const size_t pixel = size_t(std::lround(at.v * float(ours.m_height)) + y) * ours.m_width + size_t(std::lround(at.u * float(ours.m_width)) + x);
                is_shape[pixel] = true, picture.insert(picture.end(), &now[pixel * 4], &now[pixel * 4] + 4);
            }
        pictures.insert(picture);
    }
    bool same = now.size() == before.size();
    for (size_t i = 0; same && i < now.size(); ++i) same = is_shape[i / 4] || now[i] == before[i];
    check(pictures.size() == text::kShapeCount && same, "they are four pictures, and the font's other pixels are as they were");
}

// What stands in the place of the pictures of buttons, before the gamepad goes and after.
void look_at_signs(uint32_t frame) {
    if (frame == kSteps - 6) look_at_shapes();
    if (frame != kSteps - 6 && frame != kSteps - 3) return;
    auto* const mode = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")));
    const auto* const menu = mode ? static_cast<const CLowerScreenMenu*>(mode->m_menu.get()) : nullptr;
    if (!menu) return;
    const auto shows = [](const CDisplayObject* widget, const char* name) {
        const auto* const sprite = static_cast<const CSprite*>(widget);
        if (!sprite || !sprite->m_button) return false;
        const SpriteItem* const other = sprite->m_button->other_picture();
        return *name ? other && other->m_name == name && !sprite->m_button->is_text() : !other && sprite->m_button->is_text();
    };
    const bool with_pad = frame == kSteps - 6;
    const char* const names[] = {with_pad ? "B" : "", with_pad ? "A" : "", with_pad ? "Y" : "", with_pad ? "X" : ""};
    check(shows(menu->m_accept.m_icon, names[0]) && shows(menu->m_back.m_icon, names[1]), with_pad ? "yes and back have the gamepad's own letters" : "without the gamepad they have the keys");
    check(shows(menu->m_copy.m_icon_b, names[2]) && shows(menu->m_erase.m_icon_b, names[3]), with_pad ? "so have copying and erasing" : "so have these two");
    if (with_pad) SDL_DetachVirtualJoystick(pad_id);
}

}  // namespace

msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput& input) { at_step(frame, input), look_at_signs(frame); }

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
        write_save("profile0", 40), write_save("profile0", 50);
        write_save("profile1", 150), write_save("profile1", 250);
        write_save("profile2", 350);
        damage(folder / "profile0" / "common.bmssv"), damage(folder / "profile0.before" / "common.bmssv"), damage(folder / "profile1" / "common.bmssv");
        std::filesystem::remove(folder / "profile2" / file::SaveKeeper::kProof);
        before = all_in(folder);
        g_damaged_save_text = u"made up";

        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // none of the ones on the desk
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        PcInput input{ControlSettings{}};
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD) || !input.start()) return std::fprintf(stderr, "SDL has no gamepads: %s\n", SDL_GetError()), 1;
        pad_id = SDL_AttachVirtualJoystick(&what);
        pad = pad_id ? SDL_OpenJoystick(pad_id) : nullptr;
        if (!pad) return std::fprintf(stderr, "SDL has no made-up gamepad: %s\n", SDL_GetError()), 1;
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(pad, trigger, SDL_JOYSTICK_AXIS_MIN);
        text::g_button_sign = [&](uint64_t each) { return sign_of(each, input.playing()); };
        MadeUpInput presses{{}};
        run_game(kSteps, input, *files, nullptr, &presses);
        check(copies == 3 && came_back == 2 && !visits.contains(34) && !visits.contains(14), "Continue led back to the files twice, all was copied, and no game started");
        saving().keep_in(nullptr);
        SDL_CloseJoystick(pad);
        text::g_button_sign = {};
    }
    std::filesystem::remove_all(folder);
    constexpr int kChecks = 29;
    std::printf("%d right, %d wrong\n", right, wrong);
    return right == kChecks && !wrong ? 0 : 1;
}
