// The page that sets up the controls, walked through with made-up keys and a made-up gamepad, in a hidden window of SDL's driver without a screen: what it
// writes is what PcInput then goes by, and what else was changed in that file stays. The page itself is the setup kit's and has its tests there.
#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "app/controls_page.h"
#include "game/input/input_source.h"
#include "game/input/inputs.h"
#include "platform/fs/whole_file.h"
#include "platform/input/button_names.h"
#include "platform/settings/settings.h"
#include "platform/system/close_request.h"

using namespace msr;
using namespace msr::game;

namespace {

int checks = 0, failures = 0;

void check(bool right, const char* what, int line) {
    ++checks;
    if (!right) {
        ++failures;
        std::printf("line %d: %s\n", line, what);
    }
}
#define CHECK(x) check((x), #x, __LINE__)

using Names = std::vector<std::string>;

// The program's side, stepped as run_game does it.
struct Program {
    Program(const std::string& folder, const Strings& strings, const SetupMenu* menu = nullptr) : folder(folder), input(settings()) {
        input.start();
        window = SDL_CreateWindow("", 800, 480, SDL_WINDOW_HIDDEN);
        page = std::make_unique<ControlsPage>(window, folder, "settings.toml", strings, input, menu);
    }
    ~Program() {
        page.reset();
        SDL_DestroyWindow(window);
    }
    ControlSettings settings() {
        std::vector<Message> problems;
        const ControlSettings read = load_settings(folder + "settings.toml", &problems).controls;
        CHECK(problems.empty());
        return read;
    }
    void step() {
        SDL_UpdateJoysticks();
        for (SDL_Event event; SDL_PollEvent(&event);) page->handle_event(event);
        page->step();
        input.step();
    }
    void key(SDL_Scancode code, bool down, SDL_Keymod with = SDL_KMOD_NONE) {
        SDL_Event event = {};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.key.scancode = code;
        event.key.key = code == SDL_SCANCODE_Z ? SDLK_Y : SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);   // Z as a German keyboard has it
        event.key.mod = with;
        event.key.down = down;
        SDL_PushEvent(&event);
        step();
    }
    void tap(SDL_Scancode code, SDL_Keymod with = SDL_KMOD_NONE) { key(code, true, with), key(code, false, with); }
    void hold(SDL_Scancode code) {
        key(code, true);
        wait();
        key(code, false);
    }
    void wait() {   // as long as it takes to skip one, by the clock that the page reads: in WSL a sleep of 1050 ms was seen to end after 997 of that one's
        for (const Uint64 from = SDL_GetTicks(); SDL_GetTicks() - from < 1050;) SDL_Delay(10);
        step();
    }
    void open_or_close() {
#ifdef __APPLE__
        tap(SDL_SCANCODE_F1, SDL_KMOD_LSHIFT | SDL_KMOD_LGUI);
#else
        tap(SDL_SCANCODE_F1, SDL_KMOD_LSHIFT | SDL_KMOD_LALT);
#endif
    }
    PadSample pad() {
        PadSample sample;
        input.newest_pad(&sample);
        return sample;
    }

    std::string folder;
    PcInput input;
    SDL_Window* window;
    std::unique_ptr<ControlsPage> page;
};

struct MadeUpGamepad {
    MadeUpGamepad() {
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        what.naxes = SDL_GAMEPAD_AXIS_COUNT;
        what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        id = SDL_AttachVirtualJoystick(&what);
        joystick = SDL_OpenJoystick(id);
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    }
    ~MadeUpGamepad() {
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
    }
    void button(Program& program, SDL_GamepadButton b, bool down) { SDL_SetJoystickVirtualButton(joystick, b, down), program.step(); }
    void tap(Program& program, SDL_GamepadButton b) { button(program, b, true), button(program, b, false); }
    void axis(Program& program, SDL_GamepadAxis a, Sint16 v) { SDL_SetJoystickVirtualAxis(joystick, a, v), program.step(); }
    SDL_JoystickID id;
    SDL_Joystick* joystick;
};

// A gamepad that SDL has no layout for.
struct Unknown {
    Unknown(const char* name, Uint16 product) {
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_UNKNOWN;
        what.vendor_id = 0x7E57, what.product_id = product;
        what.naxes = 2, what.nbuttons = 12, what.nhats = 1;
        what.name = name;
        id = SDL_AttachVirtualJoystick(&what);
        CHECK(id && !SDL_IsGamepad(id));
    }
    ~Unknown() { SDL_DetachVirtualJoystick(id); }
    SDL_JoystickID id;
};

// A new player without a gamepad: the page is there at once, and asks for the keys.
void the_keyboard(const std::string& folder, const Strings& strings) {
    Program program(folder, strings);
    CHECK(!program.page->holds_game());
    program.step();
    CHECK(program.page->holds_game());
    program.tap(SDL_SCANCODE_RIGHT);    // from the list of pages into this one, where the keyboard comes first
    program.tap(SDL_SCANCODE_RETURN);
    CHECK(!program.page->took_new_controls());
    // Moving, then B, Y, X, A, L, R, the D-pad, START, the map and what the lower screen was touched for.
    for (const SDL_Scancode each : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_SPACE, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C,
                                    SDL_SCANCODE_LSHIFT, SDL_SCANCODE_V, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_RETURN, SDL_SCANCODE_TAB})
        program.tap(each);
    for (const SDL_Scancode each : {SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_R}) program.tap(each);
    program.hold(SDL_SCANCODE_F5);   // the Grapple Beam and SELECT are skipped, and not the map's way back to Samus between them
    program.tap(SDL_SCANCODE_F9);
    program.hold(SDL_SCANCODE_F5);
    for (const SDL_Scancode each : {SDL_SCANCODE_T, SDL_SCANCODE_G, SDL_SCANCODE_F})
        program.tap(each);
    CHECK(!program.page->took_new_controls());   // one is missing
    program.tap(SDL_SCANCODE_H);
    CHECK(program.page->took_new_controls() && !program.page->took_new_controls());
    CHECK(program.page->holds_game() && !program.pad().held);

    const ControlSettings read = program.settings();
    const char* const wanted[kControlCount] = {"C", "Space", "X", "Z", "Left Shift", "V", "", "", "Return", "Backspace", "1", "2", "3", "4",
                                               "Up", "Down", "Left", "Right", "T", "G", "F", "H", "Tab", "F6", "F7", "R", "G", "F9"};
    for (int i = 0; i < kControlCount; ++i) {
        const Names its = *wanted[i] ? Names{wanted[i]} : Names{};
        CHECK(read.keys[size_t(i)] == its && program.input.in_use().keys[size_t(i)] == its);
    }
    CHECK(read.buttons == ControlSettings{}.buttons && read.gamepads.empty());

    program.open_or_close();
    CHECK(!program.page->holds_game());
    program.key(SDL_SCANCODE_SPACE, true);
    CHECK(program.pad().held == kButtonB);
    program.key(SDL_SCANCODE_SPACE, false);
    program.key(SDL_SCANCODE_K, true);   // what it was before
    CHECK(program.pad().held == 0);
    program.key(SDL_SCANCODE_K, false);
    CHECK(button_name(kInputB, program.input.in_use(), nullptr, strings) == "Space");
}

// Closed without setting anything up it doesn't come again: not for the keyboard, and not for a gamepad that SDL doesn't know, but for another one it does.
void closed_as_it_is(const std::string& folder, const Strings& strings) {
    const auto opens = [&](bool was_there) {
        Program program(folder, strings);
        program.step();
        const bool open = program.page->holds_game();
        if (open) program.tap(SDL_SCANCODE_ESCAPE), program.tap(SDL_SCANCODE_ESCAPE);
        CHECK(!program.page->holds_game());
        program.step();
        CHECK(!program.page->holds_game() && program.settings().keys == ControlSettings{}.keys && program.settings().keyboard_in_file);
        const auto before = program.settings().gamepads.size();
        CHECK(before == (was_there ? 1 : 0));
        return open;
    };
    CHECK(opens(false) && !opens(false));
    std::vector<uint8_t> written;
    CHECK(read_whole_file(folder + "settings.toml", &written));
    const std::string text(written.begin(), written.end());
    CHECK(text.find("\n[keyboard]\n") != std::string::npos && text.find("# [keyboard]\n") == std::string::npos && text.find("\na = ['L']\n") < text.find("\n[gamepad]\n"));
    CHECK(text.find("# a = ") == std::string::npos && text.find("\n[video]\n") != std::string::npos);
    {
        const Unknown odd("Sam's stick", 1);
        CHECK(opens(true) && !opens(true));
        Program program(folder, strings);
        program.step();
        CHECK(!program.page->holds_game());
        const Unknown other("Another", 2);   // plugged in while it runs
        program.step();
        CHECK(program.page->holds_game());
        program.open_or_close();
        CHECK(!program.page->holds_game() && program.settings().gamepads.size() == 2);
    }
    // A file of one's own keeps its lines, and gets the table at its end.
    const std::string mine = "[game]\nlanguage = 'dutch'  # mine\n";
    write_whole_file(folder + "settings.toml", mine.data(), mine.size());
    CHECK(opens(false) && !opens(false));
    CHECK(read_whole_file(folder + "settings.toml", &written) && std::string(written.begin(), written.end()).starts_with(mine + "\n[keyboard]\n"));
}

// Opened for want of a gamepad it gives way to one that is plugged in, also while it asks for the keys, and that one plays at once. Opened by the player it stays.
void plugged_in_later(const std::string& folder, const Strings& strings) {
    for (const bool asking : {false, true}) {
        std::filesystem::remove(folder + "settings.toml");
        Program program(folder, strings);
        program.step();
        CHECK(program.page->holds_game());
        if (asking) program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_RETURN), program.tap(SDL_SCANCODE_UP);
        CHECK(program.page->holds_game());
        MadeUpGamepad pad;
        program.step();
        program.step();
        CHECK(!program.page->holds_game() && program.settings().keys == ControlSettings{}.keys && program.settings().keyboard_in_file);
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, true);
        CHECK(program.pad().held == kButtonB);
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, false);
    }
    Program program(folder, strings);
    program.step();
    program.open_or_close();
    const MadeUpGamepad pad;
    program.step();
    program.step();
    CHECK(program.page->holds_game());
}

// How loud the player wants it: changed in the file since the program started, it stays as the page writes there.
void loudness_stays(const std::string& folder, const Strings& strings) {
    const std::string file = folder + "settings.toml";
    const auto put = [&](const std::string& text) { write_whole_file(file, text.data(), text.size()); };
    const auto text = [&] {
        std::vector<uint8_t> written;
        CHECK(read_whole_file(file, &written));
        return std::string(written.begin(), written.end());
    };
    const auto read = [&](size_t mistakes) {
        std::vector<Message> problems;
        const SoundSettings its = load_settings(file, &problems).sound;
        CHECK(problems.size() == mistakes);
        return its;
    };
    const auto is = [](const SoundSettings& its, int all, int music, int effects) { return its.all == all && its.music == music && its.effects == effects; };
    std::filesystem::remove(file);
    CHECK(is(read(0), 100, 100, 100) && is(read(0), 100, 100, 100));      // written, and read
    const std::string fresh = text();
    CHECK(remember_loudness(file, {70, 100, 100, 100}) && text() == fresh);
    CHECK(remember_loudness(file, {70, 100, 40, 0}) && is(read(0), 100, 40, 0) && text().size() == fresh.size() - 3 && text().find("\nmusic = 40\n") != std::string::npos);
    // Files of one's own: what isn't changed stays, and what isn't there comes to its table.
    put("[sound]  # mine\r\nmusic = 35   # not so loud\r\n[video]\r\nvsync = true\r\n");
    CHECK(remember_loudness(file, {70, 80, 5, 100}) && text() == "[sound]  # mine\r\nall = 80\r\nmusic = 5   # not so loud\r\n[video]\r\nvsync = true\r\n" && is(read(0), 80, 5, 100));
    put("[game]\nlanguage = 'dutch'\n");
    CHECK(remember_loudness(file, {70, 100, 100, 50}) && text() == "[game]\nlanguage = 'dutch'\n\n[sound]\neffects = 50\n");
    // How the gift bags are had goes the same way.
    const auto gifts = [&] { std::vector<Message> problems; return load_settings(file, &problems).gifts; };
    CHECK(remember_gifts(file, GiftSetting::kPlay) && text() == "[game]\nlanguage = 'dutch'\n\n[sound]\neffects = 50\n" && gifts() == GiftSetting::kPlay);
    put("[gifts]\nbags = 'all'  # mine\n");
    CHECK(remember_gifts(file, GiftSetting::kNone) && text() == "[gifts]\nbags = 'none'  # mine\n" && gifts() == GiftSetting::kNone);
    put(fresh);
    CHECK(gifts() == GiftSetting::kPlay && remember_gifts(file, GiftSetting::kAll) && gifts() == GiftSetting::kAll && text().size() == fresh.size() - 1);
    put("[sound]\nall = 101\nmusic = -1\neffects = loud\n");
    CHECK(is(read(3), 100, 100, 100));

    put("[keyboard]\na = ['L']\n");
    Program program(folder, strings);
    const SoundSettings wanted{70, 60, 100, 30};
    CHECK(remember_loudness(file, wanted));
    program.open_or_close();
    program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_RETURN);
    for (const SDL_Scancode each : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_SPACE, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_V,
                                    SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_RETURN, SDL_SCANCODE_TAB, SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_R, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10,
                                    SDL_SCANCODE_T, SDL_SCANCODE_G, SDL_SCANCODE_F, SDL_SCANCODE_H})
        program.tap(each);
    CHECK(program.page->took_new_controls() && is(read(0), 60, 100, 30));
    program.open_or_close();
    CHECK(!program.page->holds_game() && is(read(0), 60, 100, 30) && program.settings().keys[kB] == Names{"Space"});
}

// With the keyboard set up it doesn't open by itself. The gamepad's own buttons open it, and are asked for.
void a_gamepad(const std::string& folder, const Strings& strings) {
    Program program(folder, strings);
    program.step();
    program.step();
    CHECK(!program.page->holds_game());
    MadeUpGamepad pad;
    program.step();
    CHECK(program.input.playing() && !program.page->holds_game());
    pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, true);
    CHECK(program.pad().held == kButtonB);
    pad.button(program, SDL_GAMEPAD_BUTTON_BACK, true);
    pad.button(program, SDL_GAMEPAD_BUTTON_NORTH, true);
    CHECK(program.page->holds_game() && program.pad().held == 0);   // the game's B is let go
    for (const SDL_GamepadButton each : {SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_SOUTH}) pad.button(program, each, false);
    program.tap(SDL_SCANCODE_RIGHT);
    program.tap(SDL_SCANCODE_DOWN);     // below the keyboard
    program.tap(SDL_SCANCODE_RETURN);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHTX, 30000);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHTX, 0);
    for (const SDL_GamepadButton each : {SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
                                         SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                                         SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_LEFT_STICK})
        pad.tap(program, each);
    pad.axis(program, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MAX);
    pad.axis(program, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MAX);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    pad.tap(program, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    for (const bool down : {true, false})   // the Grapple Beam gets two buttons together
        pad.button(program, SDL_GAMEPAD_BUTTON_RIGHT_STICK, down), pad.button(program, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, down);
    pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, true), program.wait(), pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, false);   // the map's way back to Samus is skipped
    pad.tap(program, SDL_GAMEPAD_BUTTON_BACK);
    CHECK(!program.page->took_new_controls());
    pad.button(program, SDL_GAMEPAD_BUTTON_EAST, true);   // the hotkey is skipped, and what skips it is still held as the page closes
    program.wait();
    CHECK(program.page->took_new_controls());
    program.open_or_close();
    CHECK(!program.page->holds_game() && program.pad().held == 0);
    pad.button(program, SDL_GAMEPAD_BUTTON_EAST, false);

    const ControlSettings& used = program.input.in_use();
    CHECK(used.buttons[kB] == Names{"east"} && used.buttons[kY] == Names{"north"} && used.buttons[kX] == Names{"west"} && used.buttons[kA] == Names{"south"});
    CHECK(used.buttons[kMap] == Names{"leftstick"} && used.buttons[kSelect] == Names{"back"} && used.buttons[kBall] == Names{"lefttrigger"} && used.buttons[kSuperMissile] == Names{"righttrigger"} &&
          used.buttons[kSwitchBeam] == Names{"rightstick"} && used.buttons[kGrapple] == Names{"rightstick+dpright"} && used.buttons[kZL].empty() && used.circle_pad == "right");
    pad.button(program, SDL_GAMEPAD_BUTTON_EAST, true);
    CHECK(program.pad().held == kButtonB);
    pad.button(program, SDL_GAMEPAD_BUTTON_EAST, false);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHTX, SDL_JOYSTICK_AXIS_MAX);
    CHECK(program.pad().x == kFarthest && program.pad().second_x == 0);
    pad.axis(program, SDL_GAMEPAD_AXIS_RIGHTX, 0);
    pad.tap(program, SDL_GAMEPAD_BUTTON_LEFT_STICK);
    program.step();

    const ControlSettings read = program.settings();
    char guid[33];
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(pad.id), guid, sizeof guid);
    CHECK(read.gamepads.size() == 1 && read.gamepads.count(guid) && read.on_gamepad(guid).buttons == used.buttons && read.keys[kB] == Names{"Space"});
    for (const bool down : {true, false}) {
        pad.button(program, SDL_GAMEPAD_BUTTON_RIGHT_STICK, down), pad.button(program, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, down);
        CHECK(program.input.is_held(kGrapple) == down && !program.input.is_held(kSwitchBeam) && program.pad().held == 0);
    }
}

// One that SDL has no layout for is asked for its layout and then for the game's buttons, the hotkey last, which opens the page from then on.
void an_unknown_gamepad(const std::string& folder, const Strings& strings) {
    Program program(folder, strings);
    Unknown stick("Odd Stick", 9);
    SDL_Joystick* const joystick = SDL_OpenJoystick(stick.id);
    const auto button = [&](int which, bool down) { SDL_SetJoystickVirtualButton(joystick, which, down), program.step(); };
    const auto tap = [&](int which) { button(which, true), button(which, false); };
    const auto skip = [&] { button(0, true), program.wait(), button(0, false); };
    const auto push = [&](int axis) { SDL_SetJoystickVirtualAxis(joystick, axis, -32000), program.step(), SDL_SetJoystickVirtualAxis(joystick, axis, 0), program.step(); };
    const auto sides = [&] {
        for (const Uint8 side : {SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT}) SDL_SetJoystickVirtualHat(joystick, 0, side), program.step(), SDL_SetJoystickVirtualHat(joystick, 0, SDL_HAT_CENTERED), program.step();
    };
    program.step();
    CHECK(program.page->holds_game());
    program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_DOWN), program.tap(SDL_SCANCODE_RETURN);
    sides();
    for (int i = 0; i < 12; ++i) tap(i);          // START, SELECT, the lowest, right, left and top one, the shoulders, the triggers, the sticks' clicks
    push(0), push(1), skip(), skip(), skip();     // it has neither a right stick nor a HOME button
    CHECK(SDL_IsGamepad(stick.id));
    push(0);
    for (const int i : {2, 4, 5, 3, 6, 7}) tap(i);
    sides();
    for (const int i : {0, 1, 8, 9, 11, 10}) tap(i);
    skip(), skip();
    CHECK(!program.page->took_new_controls());
    tap(1);                                       // the hotkey: the map's button may be it
    CHECK(program.page->took_new_controls());
    program.open_or_close();
    CHECK(!program.page->holds_game());
    std::vector<uint8_t> file;
    CHECK(read_whole_file(folder + "settings.toml", &file) && std::string(file.begin(), file.end()).find("hotkey = [\"back\"]") != std::string::npos);
    button(1, true);
    CHECK(!program.input.map_pressed());
    button(5, true);
    CHECK(program.page->holds_game() && program.pad().held == 0);
    button(5, false), button(1, false);
    CHECK(!program.input.map_pressed());
    SDL_CloseJoystick(joystick);
}

// The usual hotkey held with START ends the program, and by itself it stays the game's: the back button, where there is no other.
void the_program_ends(const std::string& folder, const Strings& strings) {
    const std::string text = "[gamepad]\nhotkey = ['back']\n";
    write_whole_file(folder + "settings.toml", text.data(), text.size());
    MadeUpGamepad pad;
    Program program(folder, strings);
    program.step();
    CHECK(!program.page->holds_game());   // a gamepad that SDL knows is enough
    pad.button(program, SDL_GAMEPAD_BUTTON_BACK, true);
    CHECK(!program.input.map_pressed());
    pad.button(program, SDL_GAMEPAD_BUTTON_BACK, false);
    CHECK(program.input.map_pressed());
    pad.button(program, SDL_GAMEPAD_BUTTON_BACK, true);
    pad.button(program, SDL_GAMEPAD_BUTTON_START, true);
    CHECK(!close_requested() && program.pad().held == 0);
    program.wait();
    CHECK(close_requested());
}

std::string text_of(const std::string& file) {
    std::vector<uint8_t> written;
    CHECK(read_whole_file(file, &written));
    return {written.begin(), written.end()};
}
void put(const std::string& file, const std::string& text) { write_whole_file(file, text.data(), text.size()); }

constexpr SDL_Scancode kAllKeys[] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_SPACE, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_LSHIFT,
                                     SDL_SCANCODE_V, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_RETURN, SDL_SCANCODE_TAB, SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_R,
                                     SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_T, SDL_SCANCODE_G, SDL_SCANCODE_F, SDL_SCANCODE_H};

// The whole menu shows its keys first, and the game waits for that. What ends it isn't the game's.
void the_start(const std::string& folder, const Strings& strings) {
    const std::string file = folder + "settings.toml", mine = "[game]\nlanguage = 'dutch'\n";
    const SetupMenu menu;
    {   // a gamepad is there
        put(file, mine);
        MadeUpGamepad pad;
        Program program(folder, strings, &menu);
        CHECK(program.page->holds_game());
        program.step();
        CHECK(program.page->holds_game());
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, true);
        CHECK(!program.page->holds_game() && program.pad().held == 0);
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, false);
        program.step();
        CHECK(!program.page->holds_game() && text_of(file) == mine);   // nobody set anything up
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, true);
        CHECK(program.pad().held == kButtonB);
        pad.button(program, SDL_GAMEPAD_BUTTON_SOUTH, false);
        // The pause menu's "Controls" is the page for the controls, and not the first one: it asks for the keys at once.
        program.page->open();
        CHECK(program.page->holds_game());
        program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_RETURN);
        for (const SDL_Scancode each : kAllKeys) program.tap(each);
        CHECK(program.page->took_new_controls() && program.settings().keys[kB] == Names{"Space"});
        program.open_or_close();
        CHECK(!program.page->holds_game());
    }
    {   // neither a gamepad nor keys in the file: the page for the controls comes after the start, until there is a gamepad
        put(file, mine);
        Program program(folder, strings, &menu);
        program.step();
        program.tap(SDL_SCANCODE_A);
        CHECK(program.page->holds_game() && program.pad().held == 0);
        const MadeUpGamepad pad;
        program.step(), program.step();
        CHECK(!program.page->holds_game() && program.settings().keyboard_in_file);
    }
    {   // a gamepad comes while the keys are shown: no page
        put(file, mine);
        Program program(folder, strings, &menu);
        program.step();
        const MadeUpGamepad pad;
        program.step(), program.step();
        CHECK(program.page->holds_game());
        program.tap(SDL_SCANCODE_A);
        program.step();
        CHECK(!program.page->holds_game() && text_of(file) == mine);
        put(file, mine + "[keyboard]\na = ['L']\n");
    }
    {   // keys in the file: nothing comes after it
        Program program(folder, strings, &menu);
        program.step();
        program.tap(SDL_SCANCODE_A);
        program.step();
        CHECK(!program.page->holds_game());
        program.page->open();
        const MadeUpGamepad pad;
        program.step(), program.step();
        CHECK(program.page->holds_game());   // asked for, it stays
    }
}

void the_first_words(const std::string& folder, const Strings& strings) {
    const std::string file = folder + "settings.toml", alone = strings.text({"setup.splash", {}});
    const auto with = [&](const char* held) { return alone + " " + strings.text({"setup.splash_pad", {{"held", held}, {"pressed", strings.text({"button.letter_y", {}})}}}); };
    put(file, "");
    const MadeUpGamepad pad;
    SDL_Gamepad* const its = SDL_OpenGamepad(pad.id);
    CHECK(splash_line(file, nullptr, strings) == alone);
    CHECK(splash_line(file, its, strings) == with("Back"));
    put(file, "[gamepad]\nhotkey = ['leftshoulder']\n");
    CHECK(splash_line(file, its, strings) == with("Left Shoulder"));
    put(file, "[gamepad]\nhotkey = []\n");   // the player wants none
    CHECK(splash_line(file, its, strings) == alone);
    SDL_CloseGamepad(its);
}

// DISPLAY's choices, and RESET SETTINGS with the keyboard set up after it in the same run.
void the_settings(const std::string& folder, const Strings& strings) {
    const std::string file = folder + "settings.toml";
    const auto read = [&] { std::vector<Message> problems; const Settings its = load_settings(file, &problems); CHECK(problems.empty()); return its; };
    put(file, "[game]\ndump = 'C:\\games\\mine.3ds'\nlanguage = 'dutch'\n[view]\nhud_size = 100\nsharpness = 3  # mine\n[keyboard]\na = ['P']\n");
    ViewSettings view = read().view;
    std::vector<int> drawn;
    std::vector<bool> filled;
    bool may_fill = false;
    SetupMenu menu;
    menu.display = display_choices(strings, view, [&] { CHECK(remember_view(file, view)); }, [&](bool on) { filled.push_back(on); return may_fill; }, [&](int times) { drawn.push_back(times); });
    CHECK(menu.display.size() == 5 && menu.display[1].names.size() == 5 && menu.display[1].current() == -1);
    const std::string as_it_was = text_of(file);
    CHECK(menu.display[0].current() == 0 && menu.display[0].choose(1).empty() && menu.display[0].current() == 0 && text_of(file) == as_it_was);   // the system refuses
    may_fill = true;
    CHECK(!menu.display[0].choose(1).empty() && menu.display[0].current() == 1 && filled == (std::vector<bool>{true, true}));
    CHECK(menu.display[1].choose(4).empty() && drawn == std::vector<int>{9} && menu.display[1].current() == 4);
    for (size_t i = 2; i < 5; ++i) {
        const int had = menu.display[i].current();
        CHECK(had == 1 && !menu.display[i].choose(!had).empty() && menu.display[i].current() == !had);
    }
    CHECK(text_of(file) == "[game]\ndump = 'C:\\games\\mine.3ds'\nlanguage = 'dutch'\n[view]\nwide = false\nsharp_letters = false\nnew_hud = false\nfull_screen = true\nhud_size = 100\nsharpness = 9  # mine\n[keyboard]\na = ['P']\n");

    menu.reset = [&] {
        if (!reset_settings(file)) return false;
        view = read().view;
        return true;
    };
    Program program(folder, strings, &menu);
    program.step();
    program.tap(SDL_SCANCODE_A);
    CHECK(program.input.in_use().keys[kA] == Names{"P"});
    program.open_or_close();
    for (int i = 0; i < 4; ++i) program.tap(SDL_SCANCODE_DOWN);   // GAME FILES, DISPLAY, CONTROLLERS, REPORT A PROBLEM, RESET SETTINGS
    program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_RETURN);
    CHECK(read().view.hud_size == 100);                            // it asks first
    program.tap(SDL_SCANCODE_UP), program.tap(SDL_SCANCODE_RETURN);
    const Settings fresh = read();
    CHECK(fresh.dump == "C:\\games\\mine.3ds" && fresh.language == 8 && fresh.view.hud_size == ViewSettings{}.hud_size && fresh.view.sharpness == 0 && fresh.view.wide && fresh.view.new_hud && fresh.view.sharp_letters && !fresh.view.full_screen);
    CHECK(program.page->took_new_controls() && program.input.in_use().keys[kA] == Names{"L"});
    program.open_or_close();
    program.page->open();
    program.tap(SDL_SCANCODE_RIGHT), program.tap(SDL_SCANCODE_RETURN);
    for (const SDL_Scancode each : kAllKeys) program.tap(each);
    program.open_or_close();
    const Settings after = read();
    CHECK(after.controls.keys[kB] == Names{"Space"} && after.dump == fresh.dump && after.language == 8 && after.view.sharpness == 0 && after.view.wide && after.view.new_hud && after.view.sharp_letters);
    CHECK(std::filesystem::remove_all(folder + "Backups") > 1);    // the kit's copy of what was there
}

}  // namespace

int main(int count, char** arguments) {
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");   // only the made-up gamepads: none of the ones on the desk
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // the Mac's own, which takes what the two leave
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "RE_KIT_TEST");   // it keeps the page shut
    Strings strings;
    if (count < 2 || !strings.load(arguments[1]) || !SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("no table of texts, or SDL doesn't start: %s\n", SDL_GetError());
        return 1;
    }
    std::error_code error;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr_controls_page_test_" + std::to_string(SDL_GetTicksNS()));
    std::filesystem::create_directories(folder);
    const std::string at = folder.string() + "/";
    closed_as_it_is(at, strings);
    std::filesystem::remove(folder / "settings.toml");
    plugged_in_later(at, strings);
    std::filesystem::remove(folder / "settings.toml");
    loudness_stays(at, strings);
    std::filesystem::remove(folder / "settings.toml");
    the_keyboard(at, strings);
    a_gamepad(at, strings);
    an_unknown_gamepad(at, strings);
    the_start(at, strings);
    the_first_words(at, strings);
    the_settings(at, strings);
    the_program_ends(at, strings);
    int files = 0;
    for (const auto& each : std::filesystem::directory_iterator(folder)) files += each.path().filename() != "settings.toml";
    CHECK(files == 0);
    std::filesystem::remove_all(folder, error);
    SDL_Quit();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
