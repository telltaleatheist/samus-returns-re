// The page that asks for the player's copy, without a window: what it says about each file, and by what its button is pressed. first_start.py makes the files and
// reads what this prints. The system's file window is never opened: a stand-in answers for it.
//     first_start_test <strings.csv> <picture folder or ""> <file>...
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>   // on Windows, main's arguments as UTF-8

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "app/first_start.h"
#include "platform/fs/game_code.h"
#include "platform/gfx/graphics_card.h"
#include "platform/settings/settings.h"
#include "rekit/sdl/pickers.h"
#include "rekit/sdl/theme.h"

using namespace msr;

namespace {

int failures = 0;
#define CHECK(x) ((x) ? void() : void((++failures, std::printf("line %d: %s\n", __LINE__, #x))))

std::vector<rekit::sdl::PickerAsk> asked;   // the file windows that would be open

void answer(const char* path) {   // null: it couldn't be opened; "": closed without a choice
    CHECK(asked.size() == 1);
    if (asked.empty()) return;
    const rekit::sdl::PickerAsk ask = asked.back();
    asked.clear();
    const char* const files[] = {path && *path ? path : nullptr, nullptr};
    ask.done(ask.user, path ? files : nullptr, 0);
}

SDL_Event key(SDL_Scancode code, bool again = false) {
    SDL_Event e = {};
    e.type = SDL_EVENT_KEY_DOWN, e.key.scancode = code, e.key.repeat = again;
    return e;
}
SDL_Event pad(SDL_GamepadButton button) {
    SDL_Event e = {};
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN, e.gbutton.button = Uint8(button);
    return e;
}
SDL_Event mouse(bool down, float x, float y) {
    SDL_Event e = {};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = SDL_BUTTON_LEFT, e.button.x = x, e.button.y = y;
    return e;
}
SDL_Event drop(const char* path) {
    SDL_Event e = {};
    e.type = SDL_EVENT_DROP_FILE, e.drop.data = path;
    return e;
}

void save(const FirstStart& page, const std::string& folder, const std::string& name) {
    if (folder.empty()) return;
    const gfx::WindowPicture& p = page.picture();
    SDL_Surface* const surface = SDL_CreateSurfaceFrom(p.width, p.height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(p.pixels), p.pitch);
    CHECK(SDL_SaveBMP(surface, (folder + "/" + name + ".bmp").c_str()));
    SDL_DestroySurface(surface);
}

constexpr int kWide = 1278, kHigh = 720;

void its_button(const Strings& strings) {
    std::vector<std::string> taken;
    FirstStart page(strings, 426, 240, nullptr, [&](const std::string& path, Message* why) {
        taken.push_back(path);
        *why = {"dump.not_3ds", {{"file", path}}};
        return path == "right";
    });
    page.step(kWide, kHigh, 2);
    const SDL_FRect at = page.button();
    CHECK(at.w > 100 && at.x > 0 && at.x + at.w < kWide && at.y > 0 && at.y + at.h < kHigh);
    const uint64_t first = page.picture().serial;
    page.step(kWide, kHigh, 2);
    CHECK(page.picture().serial == first);   // drawn once

    const float x = (at.x + at.w / 2) / 2, y = (at.y + at.h / 2) / 2;   // the mouse's points have two pixels here
    const std::vector<std::vector<SDL_Event>> presses = {{key(SDL_SCANCODE_RETURN)}, {key(SDL_SCANCODE_KP_ENTER)}, {key(SDL_SCANCODE_SPACE)}, {pad(SDL_GAMEPAD_BUTTON_SOUTH)}, {pad(SDL_GAMEPAD_BUTTON_EAST)},
                                                         {pad(SDL_GAMEPAD_BUTTON_START)}, {mouse(true, x, y), mouse(false, x, y)}};
    for (const auto& press : presses) {
        for (const SDL_Event& each : press) page.handle_event(each);
        for (const SDL_Event& each : press) page.handle_event(each);   // one file window at a time
        answer("");
        page.step(kWide, kHigh, 2);
        CHECK(page.words().problem.empty() && taken.empty());          // closed without a choice: as before
    }
    CHECK(page.try_again().w == 0);
    for (const SDL_Event& each : {key(SDL_SCANCODE_RETURN, true), key(SDL_SCANCODE_A), pad(SDL_GAMEPAD_BUTTON_DPAD_UP), mouse(true, x, y), mouse(false, 1, 1), mouse(true, 1, 1), mouse(false, x, y), mouse(true, x * 2, y * 2)})
        page.handle_event(each);
    CHECK(asked.empty());

    page.handle_event(key(SDL_SCANCODE_RETURN));
    CHECK(asked.size() == 1 && asked[0].filter_count == 2 && std::string(asked[0].filters[0].pattern) == "3ds;cci;cxi;cia");
    answer(nullptr);
    page.step(kWide, kHigh, 2);
    CHECK(page.words().problem == strings.text({"first.no_file_window", {}}));
    CHECK(page.picture().serial > first);

    page.handle_event(key(SDL_SCANCODE_RETURN));
    answer("C:\\games\\wrong.txt");
    CHECK(taken.empty());   // on whichever thread it answers, the file is looked at in the page's own step
    page.step(kWide, kHigh, 2);
    CHECK(taken == std::vector<std::string>{"C:\\games\\wrong.txt"} && !page.is_done());
    CHECK(page.words().problem == strings.text({"dump.not_3ds", {{"file", "wrong.txt"}}}));   // without its folder
    CHECK(page.words().button == strings.text({"first.choose_again", {}}));
    CHECK(page.button().y == at.y && page.button().h == at.h);   // nothing jumps under the mouse

    page.handle_event(key(SDL_SCANCODE_RETURN));
    answer("right");
    page.step(kWide, kHigh, 2);
    CHECK(page.is_done() && page.words().problem.empty() && page.words().button.empty() && page.button().w == 0);
    page.handle_event(key(SDL_SCANCODE_RETURN));
    page.handle_event(drop("another"));
    CHECK(asked.empty() && taken.size() == 2);   // one is enough
}

// A file that is gone, as on a drive that isn't there: the same one can be tried again, and a long name loses its middle.
void gone(const Strings& strings) {
    const std::string path = "/drives/blue/game.3ds", lengthy = "/" + std::string(50, 'a') + "\u00FC" + std::string(50, 'b') + ".3ds";
    std::vector<std::string> taken;
    bool is_back = false;
    FirstStart page(strings, 426, 240, nullptr, [&](const std::string& asked_for, Message* why) {
        taken.push_back(asked_for);
        *why = {"dump.no_file", {{"file", asked_for}}};
        return is_back;
    });
    page.step(kWide, kHigh, 1);
    const float y = page.button().y;
    page.refuse({"dump.no_file", {{"file", path}}});
    page.step(kWide, kHigh, 1);
    CHECK(page.words().problem.find(path) != std::string::npos);   // whole: it says which drive
    CHECK(page.button().y == y && page.try_again().w > 0 && page.try_again().y > y + page.button().h);
    page.handle_event(key(SDL_SCANCODE_RETURN));   // it is the one that is lit
    CHECK(taken == std::vector<std::string>{path} && asked.empty());
    page.handle_event(key(SDL_SCANCODE_UP));
    page.handle_event(pad(SDL_GAMEPAD_BUTTON_SOUTH));
    CHECK(taken.size() == 1 && asked.size() == 1);
    answer("");
    page.handle_event(pad(SDL_GAMEPAD_BUTTON_DPAD_DOWN));
    page.handle_event(pad(SDL_GAMEPAD_BUTTON_SOUTH));
    page.step(kWide, kHigh, 1);
    const SDL_FRect again = page.try_again();
    page.handle_event(mouse(true, again.x + 9, again.y + 9)), page.handle_event(mouse(false, again.x + 9, again.y + 9));
    CHECK(taken.size() == 3 && taken.back() == path && asked.empty());

    page.refuse({"dump.not_3ds", {{"file", lengthy}}});
    page.step(kWide, kHigh, 1);
    CHECK(page.try_again().w == 0);
    CHECK(page.words().problem == strings.text({"dump.not_3ds", {{"file", std::string(19, 'a') + "\u2026" + std::string(16, 'b') + ".3ds"}}}));
    page.refuse({"dump.no_file", {{"file", lengthy}}});
    CHECK(page.words().problem.find("/" + std::string(33, 'a') + "\u2026" + std::string(31, 'b') + ".3ds") != std::string::npos);
    is_back = true;
    page.handle_event(key(SDL_SCANCODE_SPACE));
    CHECK(page.is_done() && taken.back() == lengthy);   // whole
}

// The controller's own button, whichever it is, stands on the page and works.
void by_controller(const Strings& strings) {
    FirstStart::PadButton now;
    FirstStart page(strings, 426, 240, nullptr, [](const std::string&, Message*) { return false; }, [&] { return now; });
    page.step(kWide, kHigh, 1);
    CHECK(page.words().pad.empty());
    page.handle_event(pad(SDL_GAMEPAD_BUTTON_WEST));
    CHECK(asked.empty());
    now = {"Square", SDL_GAMEPAD_BUTTON_WEST};
    const uint64_t before = page.picture().serial;
    page.step(kWide, kHigh, 1);
    CHECK(page.words().pad == strings.text({"first.pad", {{"button", "Square"}}}) && page.picture().serial > before);
    page.handle_event(pad(SDL_GAMEPAD_BUTTON_WEST));
    answer("");
}

// The new HUD's colors, a cut corner, and no sounds (shared/setup-theme.json).
void its_look(const Strings& strings) {
    FirstStart page(strings, 426, 240, nullptr, [](const std::string&, Message*) { return false; });
    page.step(kWide, kHigh, 1);
    const gfx::WindowPicture& p = page.picture();
    const auto color = [&](float x, float y) {
        const uint8_t* const at = p.pixels + int(y) * p.pitch + int(x) * 4;
        return uint32_t(at[0]) << 16 | uint32_t(at[1]) << 8 | at[2];
    };
    const NewHudSettings hud;
    const SDL_FRect at = page.button();
    CHECK(color(1, 1) == hud.ground && color(at.x + 4, at.y + 4) == hud.chosen);
    CHECK(color(at.x + at.w - 4, at.y + 4) == hud.chosen && color(at.x + at.w - 4, at.y + at.h - 4) == hud.ground);
    CHECK(rekit::sdl::theme_sound({}, false).empty() && rekit::sdl::theme_sound({}, true).empty());
}

// The page is gone while the file window is still there.
void answered_too_late(const Strings& strings) {
    {
        FirstStart page(strings, 400, 480, nullptr, [](const std::string&, Message*) { return true; });
        page.handle_event(key(SDL_SCANCODE_RETURN));
    }
    CHECK(asked.size() == 1 && std::string(asked[0].filters[0].name) == strings.text({"first.dumps", {}}));
    answer("right");
}

void any_window(const Strings& strings) {
    FirstStart page(strings, 400, 480, nullptr, [](const std::string&, Message*) { return true; });
    for (const auto& [width, height] : {std::pair{0, 0}, {1, 1}, {300, 200}, {400, 480}, {3840, 2160}, {5000, 100}}) {
        page.step(width, height, 1);
        const gfx::Rect seen = gfx::fitted(400, 480, width, height);
        if (seen.width > 0) CHECK(page.picture().width == seen.width && page.picture().height == seen.height);
    }
}

}  // namespace

int main(int count, char** arguments) {
    Strings strings;
    if (count < 3 || !strings.load(arguments[1])) return 2;
    const std::string pictures = arguments[2];
    rekit::sdl::picker_opener() = [](const rekit::sdl::PickerAsk& ask) { asked.push_back(ask); };
    its_button(strings);
    gone(strings);
    by_controller(strings);
    its_look(strings);
    answered_too_late(strings);
    any_window(strings);

    std::vector<uint8_t> code;
    FirstStart page(strings, 426, 240, nullptr, [&](const std::string& path, Message* why) { return read_game_code(path, &code, why); },
                    [] { return FirstStart::PadButton{"A", SDL_GAMEPAD_BUTTON_SOUTH}; });
    page.step(kWide, kHigh, 1);
    save(page, pictures, "page");
    for (int i = 3; i < count; ++i) {
        page.handle_event(drop(arguments[i]));
        page.step(kWide, kHigh, 1);
        CHECK(!page.is_done() && code.empty());
        std::printf("%s\n", page.words().problem.c_str());
        save(page, pictures, std::to_string(i - 2));
    }
    FirstStart upright(strings, 400, 480, nullptr, [&](const std::string& path, Message* why) { return read_game_code(path, &code, why); });
    if (count > 3) upright.handle_event(drop(arguments[3]));
    upright.step(800, 960, 1);
    save(upright, pictures, "upright");
    std::printf("%d wrong\n", failures);
    return failures ? 1 : 0;
}
