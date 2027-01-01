// The PC's keys and gamepads as the game sees them: made-up events and a made-up gamepad (SDL's virtual one), with no window,
// through PcInput and the game's own input step. Also the settings the controls come from.
#include <SDL3/SDL.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/input/input_devices.h"
#include "game/input/input_queue.h"
#include "game/text/button_shapes.h"
#include "game/text/button_signs.h"
#include "platform/input/button_names.h"
#include "platform/input/pc_input.h"
#include "platform/fs/whole_file.h"
#include "platform/settings/settings.h"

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

// The game's side of the input, stepped as run_game does it.
struct Game {
    explicit Game(const ControlSettings& settings = {}) : input(settings) {
        g_clock = &clock;
        g_game = &object;
        g_input_source = &input;
        g_input_devices = &devices;
        g_input_queue = &queue;
        devices.start();
        connect_input_queue();
        listener.m_inputs = 0x3FFFFFFF;
        queue.listen(&listener);
        step();
    }
    void step() {
        for (SDL_Event event; SDL_PollEvent(&event);)
            input.handle_event(event);
        input.step();
        hear();
    }
    void hear() {
        listener.m_count = 0;
        step_input(1.0f / 30.0f);
    }
    bool held(uint64_t i) const { return devices.m_pad.is_held(i); }
    bool pressed(uint64_t i) const { return devices.m_pad.was_pressed(i); }
    bool released(uint64_t i) const { return devices.m_pad.was_released(i); }
    float value(uint64_t i) const { return devices.m_pad.value(i); }
    int heard(uint64_t i, InputEvent e) const {
        int count = 0;
        for (uint32_t m = 0; m < listener.m_count; ++m)
            count += listener.m_messages[m].m_input == i && listener.m_messages[m].m_event == e;
        return count;
    }

    PcInput input;
    GameClock clock;
    GameObject object;   // at rest: not paused
    InputDevices devices;
    InputQueue queue;
    InputListener listener;
};

void key(SDL_Scancode code, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = code;
    event.key.down = down;
    SDL_PushEvent(&event);
}

void keys_press_what_they_are_bound_to() {
    const struct { const char* key; uint64_t input; float value; } all[] = {
        {"L", kInputA, 1}, {"K", kInputB, 1}, {"I", kInputX, 1}, {"J", kInputY, 1}, {"Q", kInputL, 1}, {"E", kInputR, 1},
        {"Return", kInputStart, 1}, {"Backspace", kInputStart, 1},
        {"Up", kInputCrossY, 1}, {"Down", kInputCrossY, -1}, {"Left", kInputCrossX, -1}, {"Right", kInputCrossX, 1},
        {"W", kInputStickY, 1}, {"S", kInputStickY, -1}, {"A", kInputStickX, -1}, {"D", kInputStickX, 1},
        {"Keypad 8", kInputSecondY, 1}, {"Keypad 2", kInputSecondY, -1}, {"Keypad 4", kInputSecondX, -1}, {"Keypad 6", kInputSecondX, 1}};
    Game game;
    for (const auto& k : all) {
        const SDL_Scancode code = SDL_GetScancodeFromName(k.key);
        key(code, true);
        game.step();
        CHECK(game.held(k.input) && game.pressed(k.input) && game.value(k.input) == k.value);
        CHECK(game.heard(k.input, InputEvent::kPressed) == 1 && game.heard(k.input, InputEvent::kHeld) == 1);
        key(code, true);   // the keyboard's own repeat
        game.step();
        CHECK(game.held(k.input) && !game.pressed(k.input) && game.heard(k.input, InputEvent::kPressed) == 0);
        key(code, false);
        game.step();
        CHECK(!game.held(k.input) && !game.pressed(k.input));
    }
    const struct { const char* key; Control control; } ours[] = {{"U", kBall}, {"O", kSuperMissile}, {"F", kSwitchBeam}, {"G", kGrapple}, {"H", kMapToSamus}};
    for (const auto& k : ours) {   // the game hears nothing of them
        PadSample sample;
        key(SDL_GetScancodeFromName(k.key), true);
        game.step();
        CHECK(game.input.is_pressed(k.control) && game.input.is_held(k.control) && game.input.newest_pad(&sample) && !sample.held);
        game.step();
        CHECK(!game.input.is_pressed(k.control) && game.input.is_held(k.control));
        key(SDL_GetScancodeFromName(k.key), false);
        game.step();
        CHECK(!game.input.is_held(k.control));
    }
    key(SDL_SCANCODE_W, true);
    key(SDL_SCANCODE_D, true);
    game.step();
    const float x = game.value(kInputStickX), y = game.value(kInputStickY);
    CHECK(x == y && x > 0.70f && x < 0.71f);
    PadSample sample;
    CHECK(game.input.newest_pad(&sample) && sample.x == 109 && sample.y == 109);   // 154 along the diagonal
    key(SDL_SCANCODE_A, true);   // left and right cancel out
    game.step();
    CHECK(game.value(kInputStickX) == 0.0f && game.value(kInputStickY) == 1.0f);
}

// The game sees every press, however short, for a whole step; and one after another as two.
void no_press_is_lost_between_steps() {
    Game game;
    key(SDL_SCANCODE_L, true);
    key(SDL_SCANCODE_L, false);
    game.step();
    CHECK(game.held(kInputA) && game.pressed(kInputA) && game.heard(kInputA, InputEvent::kPressed) == 1);
    game.step();
    CHECK(!game.held(kInputA) && game.released(kInputA) && game.heard(kInputA, InputEvent::kReleased) == 1);
    game.step();
    CHECK(!game.held(kInputA) && !game.released(kInputA));

    key(SDL_SCANCODE_L, true);
    game.step();
    key(SDL_SCANCODE_L, false);
    key(SDL_SCANCODE_L, true);   // let go and pressed again within a step
    game.step();
    CHECK(game.released(kInputA));
    game.step();
    CHECK(game.pressed(kInputA));
    game.step();
    CHECK(game.held(kInputA) && !game.pressed(kInputA));
    key(SDL_SCANCODE_L, false);
    game.step();
    CHECK(game.released(kInputA));

    int presses = 0;
    for (int i = 0; i < 10; ++i) {   // a tap in every other step: 15 a second, the most a game at 30 steps can see
        key(SDL_SCANCODE_K, true);
        key(SDL_SCANCODE_K, false);
        for (int j = 0; j < 2; ++j) {
            game.step();
            presses += game.pressed(kInputB);
        }
    }
    CHECK(presses == 10);

    key(SDL_SCANCODE_A, true);   // the Circle Pad on keys too
    key(SDL_SCANCODE_A, false);
    game.step();
    CHECK(game.value(kInputStickX) == -1.0f);
    game.step();
    CHECK(game.value(kInputStickX) == 0.0f);

    game.input.touch(true, 100.0f, 50.0f);
    game.input.touch(false, 0.0f, 0.0f);
    game.step();
    float x = 0.0f, y = 0.0f;
    game.devices.m_touch.position(&x, &y);
    CHECK(game.devices.m_touch.is_touched() && x == 100.0f && y == 50.0f);
    game.step();
    CHECK(!game.devices.m_touch.is_touched());
    game.input.touch(true, 1000.0f, -5.0f);
    game.step();
    game.devices.m_touch.position(&x, &y);
    CHECK(x == 319.0f && y == 0.0f);
}

struct MadeUpGamepad {
    MadeUpGamepad() {
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        what.naxes = SDL_GAMEPAD_AXIS_COUNT;
        what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        id = SDL_AttachVirtualJoystick(&what);
        joystick = SDL_OpenJoystick(id);
        axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1.0f);
        axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -1.0f);
        settle();
    }
    ~MadeUpGamepad() {
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
    }
    static void settle() { SDL_UpdateJoysticks(); }
    void button(SDL_GamepadButton b, bool down) { SDL_SetJoystickVirtualButton(joystick, b, down); settle(); }
    void axis(SDL_GamepadAxis a, float v) { SDL_SetJoystickVirtualAxis(joystick, a, static_cast<Sint16>(SDL_lroundf(v * 32767.0f))); settle(); }
    SDL_JoystickID id;
    SDL_Joystick* joystick;
};

bool near(float a, float b) { return SDL_fabsf(a - b) < 0.015f; }

// The map lies over the game, which waits: the game isn't stepped then, only the buttons are.
void the_map_takes_the_buttons() {
    for (const bool by_gamepad : {true, false}) {
        Game game;
        CHECK(game.input.start());
        MadeUpGamepad pad;
        const auto map = [&](bool down) { by_gamepad ? pad.button(SDL_GAMEPAD_BUTTON_BACK, down) : key(SDL_SCANCODE_M, down); };
        const auto wait = [&] {
            for (SDL_Event event; SDL_PollEvent(&event);) game.input.handle_event(event);
            game.input.step();
        };
        key(SDL_SCANCODE_J, true);        // Y and L are held as it opens
        key(SDL_SCANCODE_Q, true);
        game.step();
        CHECK(game.held(kInputY) && game.held(kInputL) && !game.input.map_pressed() && !game.input.cancel_pressed());
        map(true);
        key(SDL_SCANCODE_I, true);        // and X is pressed in the same step
        wait();
        CHECK(game.input.map_pressed());
        game.input.game_waits();
        wait();
        CHECK(!game.input.map_pressed());   // still held
        map(false);
        key(SDL_SCANCODE_Q, false);
        wait();
        key(SDL_SCANCODE_Q, true);        // L was let go in between
        key(SDL_SCANCODE_D, true);
        key(SDL_SCANCODE_K, true);
        key(SDL_SCANCODE_U, true);
        wait();
        CHECK(game.input.cancel_pressed() && !game.input.map_pressed());
        game.input.game_goes_on();
        game.hear();
        CHECK(game.held(kInputY) && !game.pressed(kInputY));                                  // goes on
        CHECK(!game.held(kInputB) && !game.held(kInputX) && !game.held(kInputL) && game.value(kInputStickX) == 1.0f);
        CHECK(!game.input.is_held(kBall));
        game.step();
        CHECK(!game.held(kInputB) && !game.held(kInputX) && !game.held(kInputL));             // for as long as they are held
        key(SDL_SCANCODE_K, false);
        game.step();
        key(SDL_SCANCODE_K, true);
        game.step();
        CHECK(game.pressed(kInputB) && !game.held(kInputX));                                  // pressed anew it counts
        for (const SDL_Scancode each : {SDL_SCANCODE_J, SDL_SCANCODE_Q, SDL_SCANCODE_I, SDL_SCANCODE_D, SDL_SCANCODE_K, SDL_SCANCODE_U}) key(each, false);
        game.step();
    }
}

void the_next_gamepad_takes_over() {
    Game game;
    CHECK(game.input.start());
    MadeUpGamepad* const first = new MadeUpGamepad;
    game.step();
    MadeUpGamepad second;
    game.step();
    second.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    second.axis(SDL_GAMEPAD_AXIS_LEFTX, -1.0f);
    game.step();
    CHECK(!game.held(kInputB) && game.value(kInputStickX) == 0.0f);
    delete first;
    game.step();
    CHECK(game.held(kInputB) && game.value(kInputStickX) == -1.0f);   // as it is held, not from its next press on
}

void a_gamepad_plays() {
    Game game;
    CHECK(game.input.start());
    {
        MadeUpGamepad pad;
        CHECK(pad.id != 0 && pad.joystick);
        game.step();
        const struct { SDL_GamepadButton button; uint64_t input; } all[] = {
            {SDL_GAMEPAD_BUTTON_EAST, kInputA}, {SDL_GAMEPAD_BUTTON_SOUTH, kInputB}, {SDL_GAMEPAD_BUTTON_NORTH, kInputX},
            {SDL_GAMEPAD_BUTTON_WEST, kInputY}, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kInputL}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kInputR},
            {SDL_GAMEPAD_BUTTON_START, kInputStart}, {SDL_GAMEPAD_BUTTON_DPAD_UP, kInputUp},
            {SDL_GAMEPAD_BUTTON_DPAD_DOWN, kInputDown}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, kInputLeft}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kInputRight}};
        for (const auto& b : all) {
            pad.button(b.button, true);
            game.step();
            CHECK(game.pressed(b.input));
            pad.button(b.button, false);
            game.step();
            CHECK(game.released(b.input));
            pad.button(b.button, true);   // a tap between two steps
            pad.button(b.button, false);
            game.step();
            CHECK(game.pressed(b.input));
            game.step();
            CHECK(game.released(b.input));
        }

        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 1.0f);
        game.step();
        CHECK(game.value(kInputStickX) == 1.0f && game.value(kInputStickY) == 0.0f && game.value(kInputSecondX) == 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 0.09f);   // inside the player's dead zone
        game.step();
        CHECK(game.value(kInputStickXFull) == 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -0.7f);   // up: (0.7 - 0.1) / 0.85 of 154 is 109, less 40 of 105
        game.step();
        CHECK(near(game.value(kInputStickY), 0.657f));
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, -1.0f);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, 1.0f);
        game.step();
        CHECK(near(game.value(kInputSecondX), -0.707f) && near(game.value(kInputSecondY), -0.707f) && game.value(kInputStickX) == 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 0.0f);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, 0.0f);

        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.0f);   // half way, on a scale from -1
        game.step();
        CHECK(game.input.is_pressed(kBall) && !game.input.is_held(kSuperMissile) && !game.held(kInputZL));   // the 3DS's own ZL has no button
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1.0f);
        game.step();
        CHECK(!game.input.is_held(kBall));
        ControlSettings with_zl;
        with_zl.buttons[kZL] = {"lefttrigger"};
        game.input.use(with_zl);
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.0f);
        game.step();
        CHECK(game.pressed(kInputZL) && !game.held(kInputZR));
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1.0f);
        game.step();
        CHECK(game.released(kInputZL));
        game.input.use(ControlSettings{});

        {
            MadeUpGamepad second;   // the first one goes on playing
            game.step();
            second.button(SDL_GAMEPAD_BUTTON_EAST, true);
            game.step();
            CHECK(!game.held(kInputA));
        }
        game.step();
        pad.button(SDL_GAMEPAD_BUTTON_EAST, true);
        game.step();
        CHECK(game.held(kInputA));
    }
    game.step();   // pulled out with a button held
    CHECK(!game.held(kInputA));
}

void settings_choose_the_controls() {
    ControlSettings settings;
    settings.keys[kA] = {"Space", "1"};
    settings.keys[kB] = {};
    settings.buttons[kA] = {"leftstick"};
    settings.circle_pad = "right";
    Game game(settings);
    CHECK(game.input.start());
    MadeUpGamepad pad;
    game.step();
    key(SDL_SCANCODE_SPACE, true);
    key(SDL_SCANCODE_K, true);
    game.step();
    CHECK(game.held(kInputA) && !game.held(kInputB));
    key(SDL_SCANCODE_1, true);
    key(SDL_SCANCODE_SPACE, false);   // the other key holds it still
    game.step();
    CHECK(game.held(kInputA) && !game.released(kInputA));
    key(SDL_SCANCODE_1, false);
    pad.button(SDL_GAMEPAD_BUTTON_LEFT_STICK, true);
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 1.0f);
    game.step();
    game.step();
    CHECK(game.held(kInputA) && game.value(kInputStickX) == 1.0f && game.value(kInputSecondX) == 0.0f);
}

ControlSettings with_combinations() {
    ControlSettings settings;
    settings.buttons[kGrapple] = {"rightstick+dpright"};   // the right stick changes the beam by itself
    settings.buttons[kBall] = {"leftshoulder+dpup"};       // and the left shoulder is L, which can't wait
    return settings;
}

// As many events as they come between steps, in any order: without a combination among the settings each control is what its buttons are, in the same step. With some, this holds for all
// buttons that are in none.
void without_a_combination_nothing_changes() {
    for (const bool some : {false, true}) {
        Game game(some ? with_combinations() : ControlSettings{});
        CHECK(game.input.start());
        MadeUpGamepad pad;
        game.step();
        const auto is_in_one = [&](const std::string& button) { return some && (button == "rightstick" || button == "dpright" || button == "leftshoulder" || button == "dpup"); };
        std::array<Latch, kControlCount> wanted;
        std::array<bool, kSourceCount> down{};
        uint32_t drawn = 1;
        const auto draw = [&](uint32_t below) { return (drawn = drawn * 1664525 + 1013904223) / 65536 % below; };
        int apart = 0, presses = 0;
        for (int step = 0; step < 4000; ++step) {
            for (uint32_t i = draw(4); i > 0; --i) {
                const int source = int(draw(kSourceCount));
                down[source] = !down[source];
                SDL_Event event{};
                if (source < SDL_GAMEPAD_BUTTON_COUNT) {
                    event.type = down[source] ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
                    event.gbutton.which = pad.id, event.gbutton.button = Uint8(source), event.gbutton.down = down[source];
                } else {
                    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
                    event.gaxis.which = pad.id, event.gaxis.axis = Uint8(source == kLeftTrigger ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
                    event.gaxis.value = down[source] ? 32767 : 0;
                }
                game.input.handle_event(event);
                for (int c = 0; c < kControlCount; ++c)
                    if (*kControls[c].button) wanted[c].set(down[gamepad_source(kControls[c].button)]);
            }
            game.input.step();
            for (int c = 0; c < kControlCount; ++c) {
                const bool held = wanted[c].step();
                if (is_in_one(kControls[c].button) || (some && (c == kGrapple || c == kBall))) continue;
                apart += game.input.is_held(Control(c)) != held;
                presses += held;
            }
        }
        CHECK(apart == 0 && presses > 10000);
    }
}

void two_buttons_together() {
    Game game(with_combinations());
    CHECK(game.input.start());
    MadeUpGamepad pad;
    game.step();
    const auto stick = [&](bool down) { pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, down); };
    const auto right = [&](bool down) { pad.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, down); };
    const auto is = [&](bool grapple, bool beam, bool side) { return game.input.is_held(kGrapple) == grapple && game.input.is_held(kSwitchBeam) == beam && game.held(kInputRight) == side; };
    const auto nothing_is_left = [&] {
        game.step(), game.step();
        for (int c = 0; c < kControlCount; ++c)
            if (game.input.is_held(Control(c))) return false;
        return true;
    };
    for (const bool stick_first : {true, false}) {   // let go in either order
        stick(true), game.step();
        CHECK(is(false, false, false));
        right(true), game.step();
        CHECK(is(true, false, false) && game.input.is_pressed(kGrapple));
        stick_first ? stick(false) : right(false), game.step();
        CHECK(is(stick_first, false, false));        // the second one is the combination's until it is let go
        stick_first ? right(false) : stick(false), game.step();
        CHECK(is(false, false, false) && nothing_is_left());
    }
    stick(true), game.step(), game.step();           // alone: when it is let go, for a step
    stick(false), game.step();
    CHECK(is(false, true, false) && game.input.is_pressed(kSwitchBeam));
    game.step();
    CHECK(is(false, false, false));
    right(true), game.step();                        // the other way round is no combination
    CHECK(is(false, false, true));
    stick(true), game.step();
    CHECK(is(false, false, true));
    right(false), game.step(), right(true), game.step();
    CHECK(is(true, false, false));                   // pressed again it is
    right(false), game.step(), right(true), game.step();
    CHECK(is(true, false, false));                   // and once more, while the first is held all along
    right(false), stick(false);
    CHECK(nothing_is_left());

    pad.button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true), game.step();
    CHECK(game.pressed(kInputL));                    // at once
    pad.button(SDL_GAMEPAD_BUTTON_DPAD_UP, true), game.step();
    CHECK(game.input.is_pressed(kBall) && game.held(kInputL) && !game.pressed(kInputL) && !game.held(kInputUp));
    pad.button(SDL_GAMEPAD_BUTTON_DPAD_UP, false), pad.button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false), game.step();
    CHECK(game.released(kInputL));
    game.step();
    CHECK(!game.pressed(kInputL) && nothing_is_left());

    stick(true), right(true), right(false), stick(false), game.step();   // all within a step
    CHECK(is(true, false, false) && nothing_is_left());
    stick(true), right(true), stick(false), right(false), game.step();
    CHECK(is(true, false, false) && nothing_is_left());
    right(true), stick(true), stick(false), right(false), game.step();
    CHECK(is(false, true, true) && nothing_is_left());
}

// Of two that are held, the one pressed last; a control may have several combinations, and a trigger can be in one.
void one_button_in_several_combinations() {
    ControlSettings settings;
    settings.buttons[kGrapple] = {"lefttrigger+dpright", "back+start"};
    settings.buttons[kBall] = {"rightstick+dpright"};
    settings.buttons[kSuperMissile] = {"dpright+dpup"};
    Game game(settings);
    CHECK(game.input.start());
    MadeUpGamepad pad;
    game.step();
    const auto trigger = [&](bool down) { pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, down ? 1.0f : -1.0f); };
    const auto is = [&](bool grapple, bool ball) { return game.input.is_held(kGrapple) == grapple && game.input.is_held(kBall) == ball && !game.held(kInputRight); };
    for (const bool trigger_last : {true, false}) {
        trigger_last ? pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, true) : trigger(true);
        trigger_last ? trigger(true) : pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
        pad.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true), game.step();
        CHECK(is(trigger_last, !trigger_last));
        pad.button(SDL_GAMEPAD_BUTTON_DPAD_UP, true), game.step();
        CHECK(!game.input.is_held(kSuperMissile) && game.held(kInputUp));   // what is the second of one isn't the first of another
        pad.button(SDL_GAMEPAD_BUTTON_DPAD_UP, false), pad.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false), trigger(false), pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, false);
        game.step(), game.step();
        CHECK(is(false, false));
    }
    pad.button(SDL_GAMEPAD_BUTTON_BACK, true), pad.button(SDL_GAMEPAD_BUTTON_START, true), game.step();
    CHECK(is(true, false) && !game.held(kInputStart) && !game.input.is_held(kMap));
}

// The gamepad goes, the window is left, other settings come or the map closes, each with one or both of them down.
void nothing_stays_of_a_combination() {
    for (const bool both : {false, true}) {
        Game game(with_combinations());
        CHECK(game.input.start());
        const auto is_at_rest = [&] { return !game.input.is_held(kGrapple) && !game.input.is_held(kSwitchBeam) && !game.held(kInputRight); };
        {
            MadeUpGamepad pad;
            game.step();
            pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
            if (both) pad.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
            game.step();
            CHECK(game.input.is_held(kGrapple) == both);
        }
        for (int i = 0; i < 3; ++i) game.step(), CHECK(is_at_rest());
        MadeUpGamepad pad;
        game.step();
        const auto press = [&](bool down) {
            pad.button(SDL_GAMEPAD_BUTTON_RIGHT_STICK, down);
            if (both) pad.button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, down);
            game.step();
        };
        press(true);
        SDL_Event left{};
        left.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        game.input.handle_event(left);
        press(false);
        for (int i = 0; i < 2; ++i) CHECK(is_at_rest()), game.step();
        press(true);
        game.input.use(with_combinations());
        game.step(), game.step();
        CHECK(is_at_rest());              // and the second button does nothing of its own before it is let go
        press(false);
        for (int i = 0; i < 2; ++i) CHECK(is_at_rest()), game.step();
        game.input.game_waits();          // the map is over the game
        press(true);
        game.input.game_goes_on();
        CHECK(is_at_rest());
        press(false);
        for (int i = 0; i < 2; ++i) CHECK(is_at_rest()), game.step();
        press(true);
        CHECK(game.input.is_held(kGrapple) == both);
        press(false);
        CHECK(game.input.is_held(kSwitchBeam) != both);
    }
}

// What the setup page writes for one gamepad goes before what all have, for that one alone; and new settings count at once.
void one_gamepad_has_its_own(const std::string& folder) {
    Game game;
    CHECK(game.input.start());
    MadeUpGamepad pad;
    game.step();
    char guid[33];
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(pad.id), guid, sizeof guid);
    const std::string path = folder + "/one.toml";
    std::vector<Message> problems;
    for (const bool this_one : {true, false}) {
        std::ofstream(path) << "[gamepad]\na = [\"west\"]\nb = [\"south\"]\nhotkey = [\"back\"]\n[gamepad_device." << (this_one ? guid : "0300")
                            << "]\nname = \"A \\\"pad\\\"\"\na = [\"north\", \"nothing\"]\ncircle_pad = \"right\"\nhotkey = []\ndead_zone = 5\n[gamepad_mapping]\n0301 = \"0301,Odd,a:b0\"\n";
        problems.clear();
        const ControlSettings read = load_settings(path, &problems).controls;
        CHECK(problems.size() == 2 && problems[0].key == "settings.no_such_button" && problems[1].key == "settings.unknown_key");
        CHECK(read.buttons[kA] == std::vector<std::string>{"west"} && read.circle_pad == "left" && read.gamepads.size() == 1);
        game.input.use(read);
        CHECK(game.input.in_use().circle_pad == (this_one ? "right" : "left"));
        for (const auto button : {SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_SOUTH}) {
            pad.button(button, true);
            game.step();
            CHECK(game.held(kInputA) == (button == (this_one ? SDL_GAMEPAD_BUTTON_NORTH : SDL_GAMEPAD_BUTTON_WEST)) && game.held(kInputB) == (button == SDL_GAMEPAD_BUTTON_SOUTH));
            pad.button(button, false);
            game.step();
        }
    }
    // A new file leaves the keyboard's table out, by which the page sees that nobody has set one up.
    std::filesystem::remove(path);
    load_settings(path, &problems);
    std::vector<uint8_t> written;
    CHECK(read_whole_file(path, &written));
    const std::string text(written.begin(), written.end());
    CHECK(text.find("\n[gamepad]\n") != std::string::npos && text.find("\n[keyboard]") == std::string::npos && text.find("\n# [keyboard]\n") != std::string::npos);
}

void the_settings_file(const std::string& folder) {
    const std::string path = folder + "/settings.toml";
    std::vector<Message> problems;
    load_settings(path, &problems);   // writes the default one
    const Settings read = load_settings(path, &problems);
    const ControlSettings standard;
    CHECK(problems.empty() && std::filesystem::exists(path));
    CHECK(read.controls.keys == standard.keys && read.controls.buttons == standard.buttons && read.controls.circle_pad == "left");
    CHECK(read.controls.dead_zone == standard.dead_zone && read.controls.full_at == standard.full_at && read.controls.trigger == standard.trigger);

    CHECK(read.map.small && read.map.small_width == 30 && read.map.small_height == 34 && read.map.small_across == 2 && read.map.small_down == 3 && read.map.small_zoom == 110);
    CHECK(read.map.small_ground == 55 && read.map.small_behind == 40 && read.map.whole_width == 92 && read.map.whole_height == 90 && read.map.whole_zoom == 160 && read.map.whole_ground == 88);
    CHECK(read.map.cursor_zoom == 60 && read.map.cursor_speed == 12 && read.map.list_height == 6);
    CHECK(read.view.one && read.view.wide && read.view.hud && read.view.hud_size == 75 && read.view.hud_across == 1 && read.view.hud_down == 2 && read.view.menu_size == 100 && read.view.menu_ground == 70 && read.view.ride_size == 45);
    CHECK(read.view.title_down == 82 && read.view.skip_down == 88 && read.view.image_bar == 25 && read.view.ride_across == 2 && read.view.ride_down == 3 && read.view.ride_ground == 55 && read.view.sharpness == 0);
    CHECK(read.view.own_programs && !read.view.sharp_letters && !read.view.full_screen);
    CHECK(!read.view.new_hud && read.new_hud.motion && read.new_hud.size == 80 && read.new_hud.across == 2 && read.new_hud.down == 3 && read.new_hud.tank == 0xff6bd6);
    CHECK(read.new_hud.behind == 35 && read.new_hud.low_energy == 30 && read.new_hud.map_width == 16 && read.new_hud.map_height == 15 && read.new_hud.map_zoom == 67 && read.new_hud.map_ground == 50 && read.new_hud.low == 0xff2a3c);
    std::ofstream(path) << "[view]\nnew_hud = true\n[new_hud]\nmotion = false\nsize = 100\nbehind = 100\nlow_energy = 0\nmap_zoom = 90\ntank = '#00Ff0a'\ndna = '#12345'\ntext = 5\n";
    const Settings with_hud = load_settings(path, &problems);
    CHECK(with_hud.view.new_hud && !with_hud.new_hud.motion && with_hud.new_hud.size == 100 && with_hud.new_hud.behind == 100 && with_hud.new_hud.low_energy == 0 && with_hud.new_hud.map_zoom == 90 && with_hud.new_hud.map_width == 16 && with_hud.new_hud.tank == 0x00ff0a && with_hud.new_hud.dna == NewHudSettings{}.dna && with_hud.new_hud.text == 0xffffff);
    CHECK(problems.size() == 2 && problems[0].key == "settings.bad_color" && problems[1].key == "settings.bad_color");
    problems.clear();
    CHECK(read.sound.ahead == 70);
    std::ofstream(path) << "[sound]\nahead = 120\n";
    CHECK(load_settings(path, &problems).sound.ahead == 120 && problems.empty());
    std::ofstream(path) << "[sound]\nahead = 10\n";
    CHECK(load_settings(path, &problems).sound.ahead == 70 && problems.size() == 1 && problems[0].key == "settings.bad_number");
    problems.clear();
    std::ofstream(path) << "[view]\nsharpness = 3\n";
    CHECK(load_settings(path, &problems).view.sharpness == 3 && problems.empty());
    std::ofstream(path) << "[view]\nown_programs = false\n";
    CHECK(!load_settings(path, &problems).view.own_programs && problems.empty());
    std::ofstream(path) << "[view]\nsharp_letters = true\n";
    CHECK(load_settings(path, &problems).view.sharp_letters && problems.empty());
    std::ofstream(path) << "[view]\nfull_screen = true\n";
    CHECK(load_settings(path, &problems).view.full_screen && problems.empty());
    std::ofstream(path) << "[map]\nsmall = false\nsmall_width = 25\nwhole_ground = 0\nsmall_zoom = 401\nsmall_across = 95\nsmall_behind = 100\ncursor_speed = 20\nwide = 3\n[keyboard]\nmap = ['N']\n[gamepad]\nmap = ['start']\n";
    const Settings with_map = load_settings(path, &problems);
    CHECK(!with_map.map.small && with_map.map.small_width == 25 && with_map.map.whole_ground == 0 && with_map.map.small_zoom == 110 && with_map.map.small_across == 95 && with_map.map.small_behind == 100 && with_map.map.cursor_speed == 20);
    CHECK((with_map.controls.keys[kMap] == std::vector<std::string>{"N"}) && (with_map.controls.buttons[kMap] == std::vector<std::string>{"start"}));
    CHECK(problems.size() == 2 && problems[0].key == "settings.bad_number" && problems[1].key == "settings.unknown_key");
    problems.clear();

    std::ofstream(path) << "[keyboard]\na = ['Space', \"'\"] # two\nb = 'K'\nx = []\ny = ['J'\nl = ['Nokey', 'Q']\nr = 5\n"
                           "[gamepad]\na = ['south', 'righttrigger',]\nb = ['bottom']\ncircle_pad = 'right'\ndead_zone = 25\nfull_at = 90\ntrigger = lots\n";
    const Settings mine = load_settings(path, &problems);
    const ControlSettings& c = mine.controls;
    CHECK((c.keys[kA] == std::vector<std::string>{"Space", "'"}) && (c.keys[kB] == std::vector<std::string>{"K"}) && c.keys[kX].empty());
    CHECK(c.keys[kY] == standard.keys[kY] && c.keys[kR] == standard.keys[kR] && c.keys[kL] == standard.keys[kL]);
    CHECK((c.buttons[kA] == std::vector<std::string>{"south", "righttrigger"}) && c.buttons[kB].empty());
    CHECK(c.circle_pad == "right" && c.dead_zone == 25 && c.full_at == standard.full_at && c.trigger == standard.trigger);
    const char* const expected[] = {"settings.bad_list", "settings.no_such_key", "settings.bad_list", "settings.no_such_button",
                                    "settings.bad_number", "settings.bad_number"};
    CHECK(problems.size() == std::size(expected));
    for (size_t i = 0; i < problems.size() && i < std::size(expected); ++i)
        CHECK(problems[i].key == expected[i]);

    problems.clear();
    std::ofstream(path) << "[gamepad]\ndead_zone = 91\nfull_at = 101\ntrigger = 0\ncircle_pad = 'up'\n";
    const ControlSettings beyond = load_settings(path, &problems).controls;
    CHECK(problems.size() == 4 && problems[3].key == "settings.bad_side" && beyond.circle_pad == "left");
    CHECK(beyond.dead_zone == standard.dead_zone && beyond.full_at == standard.full_at && beyond.trigger == standard.trigger);
    // [game] language, as the 3DS's number for it.
    CHECK(read.language == 1);
    problems.clear();
    std::ofstream(path) << "[game]\nlanguage = 'dutch'\n";
    CHECK(load_settings(path, &problems).language == 8 && problems.empty());
    std::ofstream(path) << "[game]\nlanguage = 'latin'\n";
    CHECK(load_settings(path, &problems).language == 1 && problems.size() == 1 && problems[0].key == "settings.bad_language");
    problems.clear();
    const Settings added = load_settings(path, &problems, {"polish", "latin"});   // a column of the player's own texts
    CHECK(added.language == 1 && added.added_language == "latin" && problems.empty());
    // [gifts] bags: won by playing where nothing says otherwise.
    CHECK(read.gifts == GiftSetting::kPlay);
    for (const auto& [name, way] : {std::pair{"none", GiftSetting::kNone}, {"play", GiftSetting::kPlay}, {"all", GiftSetting::kAll}}) {
        problems.clear();
        std::ofstream(path) << "[gifts]\nbags = '" << name << "'\n";
        CHECK(load_settings(path, &problems).gifts == way && problems.empty());
    }
    std::ofstream(path) << "[gifts]\nbags = 'some'\n";
    CHECK(load_settings(path, &problems).gifts == GiftSetting::kPlay && problems.size() == 1 && problems[0].key == "settings.bad_gifts");
    // [video] vsync: true where nothing says otherwise.
    CHECK(read.vsync);
    problems.clear();
    write_whole_file(path, "[video]\nvsync = false # at once\n", 32);
    CHECK(!load_settings(path, &problems).vsync && problems.empty());
    write_whole_file(path, "[video]\nvsync = 'no'\n", 21);
    CHECK(load_settings(path, &problems).vsync && problems.size() == 1 && problems[0].key == "settings.bad_switch");
    CHECK(read.bloom);
    problems.clear();
    std::ofstream(path) << "[video]\nbloom = false\n";
    CHECK(!load_settings(path, &problems).bloom && problems.empty());
    problems.clear();
    // Two buttons together, which the keyboard and the sticks' directions don't have.
    std::ofstream(path) << "[gamepad]\ngrapple_beam = ['rightstick+dpright', 'guide', 'north+', 'south+south', 'back+start+north']\ncircle_up = ['back+north']\n[keyboard]\na = ['L+K']\n";
    const ControlSettings two = load_settings(path, &problems).controls;
    CHECK(two.buttons[kGrapple] == (std::vector<std::string>{"rightstick+dpright", "guide"}) && two.buttons[kCircleUp].empty() && two.keys[kA].empty());
    CHECK(problems.size() == 5 && problems[2].key == "settings.no_such_button" && problems[3].key == "settings.not_two_buttons" && problems[4].key == "settings.no_such_key");
    problems.clear();
    // [messages]: where the window with messages stands.
    CHECK(read.messages.across == 0 && read.messages.down == 0 && read.messages.size == 100);
    problems.clear();
    std::ofstream(path) << "[messages]\nacross = -20 # left\ndown = 101\nsize = 75\nwide = 3\n";
    const Settings moved = load_settings(path, &problems);
    CHECK(moved.messages.across == -20 && moved.messages.down == 0 && moved.messages.size == 75);
    CHECK(problems.size() == 2 && problems[0].key == "settings.bad_number" && problems[1].key == "settings.unknown_key");
}

// The names that stand in the game's messages in place of the 3DS's buttons.
void buttons_have_names(const char* table) {
    Strings strings;
    CHECK(strings.load(table));
    ControlSettings settings;
    const auto name = [&](uint64_t input, SDL_Gamepad* gamepad) { return button_name(input, settings, gamepad, strings); };
    CHECK(name(kInputY, nullptr) == "J" && name(kInputR, nullptr) == "E" && name(kInputStickX, nullptr) == "W A S D");
    const auto sign = [&](uint64_t input, SDL_Gamepad* gamepad) { return button_sign(input, settings, gamepad, strings); };
    CHECK(sign(kInputA, nullptr) == "[L]" && sign(kInputL, nullptr) == "[Q]" && sign(kInputLeft, nullptr) == "Lft" && sign(kInputStickX, nullptr) == "WASD");
    // In a line of ours: the picture's character where the menus show a picture, also another button's, or what they have in its place.
    CHECK(text::sign_in_line(kInputA) == u"\u262F" && text::sign_in_line(kInputB) == u"\u2630" && text::sign_in_line(kInputStickX) == u"\u2637");
    text::g_button_sign = [](uint64_t input) { return std::u16string(input == kInputA ? u"B" : input == kInputB ? u"Low" : input == kInputL ? u"X" : u""); };
    CHECK(text::sign_in_line(kInputA) == u"\u2630" && text::sign_in_line(kInputB) == u"Low" && text::sign_in_line(kInputL) == u"\u2636" && text::sign_in_line(kInputStickX) == u"\u2637");
    text::g_button_sign = {};
    settings.keys[kA] = {"Right Shift"}, settings.keys[kB] = {"B"}, settings.keys[kX] = {"Keypad 8"}, settings.keys[kY] = {"F10"};
    CHECK(sign(kInputA, nullptr) == "RS" && sign(kInputB, nullptr).empty() && sign(kInputX, nullptr) == "N8" && sign(kInputY, nullptr) == "F10");
    settings = {};
    PcInput input{settings};
    CHECK(input.start() && !input.playing());
    {
        MadeUpGamepad pad;
        for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
        SDL_Gamepad* const plays = input.playing();
        CHECK(plays != nullptr);
        if (!plays) return;
        const SDL_GamepadButtonLabel label = SDL_GetGamepadButtonLabel(plays, SDL_GAMEPAD_BUTTON_WEST);
        CHECK(name(kInputY, plays) == (label == SDL_GAMEPAD_BUTTON_LABEL_X ? "X" : "Left Button"));
        CHECK(name(kInputL, plays) == "Left Shoulder" && name(kInputStickX, plays) == "Left Stick");
        CHECK(sign(kInputY, plays) == (label == SDL_GAMEPAD_BUTTON_LABEL_X ? "X" : "Lft") && sign(kInputLeft, plays).empty() && sign(kInputStickX, plays).empty());
        CHECK(sign(kInputL, plays) == (label == SDL_GAMEPAD_BUTTON_LABEL_X ? "LB" : ""));
        settings.circle_pad = "right";
        settings.buttons[kY] = {"leftstick", "west"};
        settings.buttons[kX].clear();
        settings.buttons[kB] = {"paddle1"};
        CHECK(name(kInputStickX, plays) == "Right Stick" && name(kInputY, plays) == "Left Stick Click");
        CHECK(sign(kInputStickX, plays) == "RS" && sign(kInputY, plays) == "L3" && sign(kInputB, plays) == "paddle1");
        CHECK(name(kInputX, plays) == "I" && name(kInputB, plays) == "paddle1");   // the keyboard's; one without a name of its own
        settings.keys[kX].clear();
        CHECK(name(kInputX, plays) == "(no button)");
        settings.buttons[kGrapple] = {"rightstick+dpright"};
        CHECK(button_sign(kGrapple, settings, plays, strings) == "R3+Rgt");
        settings.buttons[kX] = {"rightstick+dpright"}, settings.buttons[kLeft] = {"leftstick+dpleft"};
        CHECK(name(kInputX, plays) == "Right Stick Click + D-Pad Right" && sign(kInputX, plays) == "+Rgt" && sign(kInputLeft, plays) == "+Lft");
    }
    for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
    settings = {};
    {   // one with Nintendo's numbers, so that SDL takes it for a Switch Pro Controller
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.vendor_id = 0x057E, what.product_id = 0x2009, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
        SDL_Gamepad* const plays = input.playing();
        CHECK(plays && SDL_GetGamepadType(plays) == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO);
        if (plays) {
            CHECK(sign(kInputA, plays).empty() && sign(kInputB, plays).empty() && sign(kInputX, plays).empty() && sign(kInputY, plays).empty() && sign(kInputR, plays).empty());   // as on the console
            CHECK(button_sign(kBall, settings, plays, strings) == "ZL" && button_sign(kSuperMissile, settings, plays, strings) == "ZR");
            CHECK(button_name(kMapToSamus, settings, plays, strings) == "Left Stick Click");
            CHECK(printed_name(plays, "back", strings) == "Minus" && printed_name(plays, "north", strings) == "X" && printed_name(plays, "leftshoulder", strings) == "Left Shoulder");
        }
        SDL_DetachVirtualJoystick(id);
    }
    for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
    {   // a PS5 gamepad's numbers: words until the menus' font has the four shapes, then a character of ours for each
        SDL_VirtualJoystickDesc what;
        SDL_INIT_INTERFACE(&what);
        what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.vendor_id = 0x054C, what.product_id = 0x0CE6, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        const SDL_JoystickID id = SDL_AttachVirtualJoystick(&what);
        for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
        SDL_Gamepad* const plays = input.playing();
        CHECK(plays && SDL_GetGamepadType(plays) == SDL_GAMEPAD_TYPE_PS5);
        if (plays) {
            const struct { uint64_t input; const char *shape, *sign, *name; } four[] = {{kInputA, "\uE041", "Cir", "Circle"}, {kInputB, "\uE040", "Crs", "Cross"}, {kInputX, "\uE043", "Tri", "Triangle"}, {kInputY, "\uE042", "Sq", "Square"}};
            for (const auto& each : four) {
                CHECK(sign(each.input, plays) == each.sign && name(each.input, plays) == each.name);
                text::g_has_shapes = true;
                CHECK(sign(each.input, plays) == each.shape && name(each.input, plays) == each.shape);
                text::g_has_shapes = false;
            }
            text::g_has_shapes = true;
            CHECK(sign(kInputL, plays) == "L1" && name(kInputL, plays) == "Left Shoulder" && sign(kInputA, nullptr) == "[L]");
            CHECK(printed_name(plays, "back", strings) == "Create" && printed_name(plays, "north", strings) == "Triangle");   // no character of the menus' font
            text::g_has_shapes = false;
        }
        SDL_DetachVirtualJoystick(id);
    }
    for (SDL_Event event; SDL_PollEvent(&event);) input.handle_event(event);
    CHECK(!input.playing() && name(kInputL, nullptr) == "Q");
    for (const ControlDefault& control : kControls) {        // each of the usual buttons has a row
        const std::string key = std::string("button.") + control.button;
        CHECK(!control.button[0] || strings.text({key, {}}) != key);
    }
}

// SDL gives nothing of a gamepad's while no window has the keyboard. Until one has had it, ours hears it all the same.
void a_gamepad_is_heard_before_the_window_has_the_keyboard() {
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    CHECK(SDL_InitSubSystem(SDL_INIT_VIDEO));
    SDL_Window* const window = SDL_CreateWindow("", 80, 48, SDL_WINDOW_HIDDEN);
    CHECK(window && !SDL_GetKeyboardFocus());
    {
        Game game;
        game.input.start();
        MadeUpGamepad pad;
        const auto hears = [&] {
            pad.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
            bool pressed = false;
            for (SDL_Event event; SDL_PollEvent(&event);) pressed |= event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN, game.input.handle_event(event);
            pad.button(SDL_GAMEPAD_BUTTON_SOUTH, false);
            for (SDL_Event event; SDL_PollEvent(&event);) game.input.handle_event(event);
            return pressed;
        };
        CHECK(!hears());
        game.input.hear_before_focus();
        CHECK(hears() && hears());
        SDL_Event focus = {};
        focus.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
        game.input.handle_event(focus);
        CHECK(!hears());   // the made-up event gives it to no window: as later, when the player is elsewhere
    }
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

}  // namespace

int main(int count, char** arguments) {
    crt::set_game_float_mode();
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");   // only the made-up gamepads: none of the ones on the desk
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // the Mac's own, which takes what the two leave
    if (!SDL_Init(SDL_INIT_EVENTS)) {
        std::printf("SDL doesn't start: %s\n", SDL_GetError());
        return 1;
    }
    keys_press_what_they_are_bound_to();
    no_press_is_lost_between_steps();
    a_gamepad_plays();
    the_map_takes_the_buttons();
    the_next_gamepad_takes_over();
    settings_choose_the_controls();
    without_a_combination_nothing_changes();
    two_buttons_together();
    one_button_in_several_combinations();
    nothing_stays_of_a_combination();
    std::error_code error;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr_pc_input_test_" + std::to_string(SDL_GetTicksNS()));
    std::filesystem::create_directories(folder);
    the_settings_file(folder.string());
    one_gamepad_has_its_own(folder.string());
    std::filesystem::remove_all(folder, error);
    buttons_have_names(count > 1 ? arguments[1] : "");
    a_gamepad_is_heard_before_the_window_has_the_keyboard();
    SDL_Quit();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
