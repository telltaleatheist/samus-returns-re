// The window over the whole screen, with SDL's driver that has no screen: made-up keys and mouse, and what SDL says of its window.
#include "check.h"
#include "platform/gfx/full_screen.h"

#include <utility>
#include <vector>

namespace {

using msr::gfx::FullScreen;

struct Size {
    int x = 0, y = 0, width = 0, height = 0;
    bool operator==(const Size&) const = default;
};
Size size_of(SDL_Window* window) {
    Size its;
    SDL_GetWindowPosition(window, &its.x, &its.y);
    SDL_GetWindowSizeInPixels(window, &its.width, &its.height);
    return its;
}

SDL_Event key(SDL_Scancode code, int mod, bool repeat = false) {
    SDL_Event event = {};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = code;
    event.key.mod = SDL_Keymod(mod);
    event.key.down = true;
    event.key.repeat = repeat;
    return event;
}

void take_events(FullScreen& its) {
    for (SDL_Event event; SDL_PollEvent(&event);) CHECK(!its.handle_event(event));
}

void by_key() {
    SDL_Window* const window = SDL_CreateWindow("", 852, 480, SDL_WINDOW_RESIZABLE);
    CHECK(window && SDL_SetWindowPosition(window, 31, 47) && SDL_SetWindowSize(window, 700, 420));
    FullScreen its(window);
    take_events(its);
    const Size before = size_of(window);
    CHECK(before == (Size{31, 47, 700, 420}));
    const SDL_DisplayMode* const desktop = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window));
    CHECK(desktop && desktop->w != 700);
    std::vector<bool> told;
    its.on_change = [&told](bool on) { told.push_back(on); };

    for (const SDL_Event& other : {key(SDL_SCANCODE_RETURN, 0), key(SDL_SCANCODE_RETURN, SDL_KMOD_LALT | SDL_KMOD_LSHIFT), key(SDL_SCANCODE_RETURN, SDL_KMOD_RALT | SDL_KMOD_LCTRL), key(SDL_SCANCODE_F, 0), key(SDL_SCANCODE_F, SDL_KMOD_LALT)})
        CHECK(!its.handle_event(other));
    CHECK(size_of(window) == before && !its.is_wanted());

    for (const auto& [code, mod] : {std::pair{SDL_SCANCODE_RETURN, SDL_KMOD_LALT}, {SDL_SCANCODE_KP_ENTER, SDL_KMOD_RALT | SDL_KMOD_NUM}}) {
        told.clear();
        CHECK(its.handle_event(key(code, mod)) && its.is_wanted());
        CHECK(its.handle_event(key(code, mod, true)) && its.is_wanted());   // held: once only, and nobody else gets it
        take_events(its);
        CHECK(size_of(window) == (Size{0, 0, desktop->w, desktop->h}) && told == std::vector<bool>{true});
        CHECK(!SDL_GetWindowFullscreenMode(window));                         // the screen's own mode stays
        CHECK(its.handle_event(key(code, mod)));
        take_events(its);
        CHECK(size_of(window) == before && told == (std::vector<bool>{true, false}) && !its.is_wanted());
    }

    told.clear();   // by the system's own button, which asks nobody here
    SDL_SetWindowFullscreen(window, true);
    take_events(its);
    CHECK(its.is_wanted() && told == std::vector<bool>{true});
    CHECK(its.set(true) && its.set(false));
    take_events(its);
    CHECK(size_of(window) == before && told.size() == 2);

    const bool is_mac = SDL_strcmp(SDL_GetPlatform(), "macOS") == 0;   // SDL's menu does it there, and the game gets no F
    CHECK(its.handle_event(key(SDL_SCANCODE_F, SDL_KMOD_LGUI | SDL_KMOD_LCTRL)) == is_mac && !its.is_wanted());
    SDL_DestroyWindow(window);
}

void from_the_start() {
    SDL_Window* const window = SDL_CreateWindow("", 852, 480, SDL_WINDOW_RESIZABLE | SDL_WINDOW_FULLSCREEN);
    FullScreen its(window);
    take_events(its);
    CHECK(its.is_wanted() && size_of(window).width != 852);
    CHECK(its.set(false));
    take_events(its);
    CHECK(size_of(window).width == 852 && size_of(window).height == 480);
    SDL_DestroyWindow(window);
}

void the_pointer() {
    SDL_Window* const window = SDL_CreateWindow("", 852, 480, SDL_WINDOW_RESIZABLE);
    FullScreen its(window);
    take_events(its);
    constexpr uint64_t kSecond = 1'000'000'000, kStays = FullScreen::kPointerStays;
    SDL_Event moved = {};
    moved.type = SDL_EVENT_MOUSE_MOTION;
    uint64_t now = kSecond;
    its.step(now), its.step(now += 10 * kStays);
    CHECK(SDL_CursorVisible());   // in a window it stays
    its.set(true);
    take_events(its);
    its.step(now), its.step(now + kStays - 1);
    CHECK(SDL_CursorVisible());
    its.step(now += kStays);
    CHECK(!SDL_CursorVisible());
    its.handle_event(moved), its.step(now += kSecond);
    CHECK(SDL_CursorVisible());
    its.step(now += kStays);
    CHECK(!SDL_CursorVisible());
    // The setup kit's menu shows it while it is open, and hides it again as it was; the mouse was moved in between.
    SDL_ShowCursor();
    its.handle_event(moved), its.step(now += kSecond);
    SDL_HideCursor();
    its.step(now += kSecond);
    its.handle_event(moved), its.step(now += kSecond);
    CHECK(SDL_CursorVisible());
    its.step(now += kStays);
    its.set(false);
    take_events(its);
    its.step(now += kSecond);
    CHECK(SDL_CursorVisible());
    SDL_DestroyWindow(window);
}

}  // namespace

int main() {
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SDL doesn't start: %s\n", SDL_GetError());
        return 1;
    }
    by_key();
    from_the_start();
    the_pointer();
    SDL_Quit();
    return finish("the whole screen");
}
