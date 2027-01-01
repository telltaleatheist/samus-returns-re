#include "platform/gfx/full_screen.h"

namespace msr::gfx {
namespace {

bool is_our_key(const SDL_KeyboardEvent& key) {
    constexpr SDL_Keymod kOthers = SDL_KMOD_CTRL | SDL_KMOD_SHIFT | SDL_KMOD_GUI;
    return (key.scancode == SDL_SCANCODE_RETURN || key.scancode == SDL_SCANCODE_KP_ENTER) && (key.mod & SDL_KMOD_ALT) && !(key.mod & kOthers);
}

// SDL's menu has Cmd + Ctrl + F and does it by itself; the game isn't to see an F.
bool is_system_key([[maybe_unused]] const SDL_KeyboardEvent& key) {
#if defined(__APPLE__)
    return key.scancode == SDL_SCANCODE_F && (key.mod & SDL_KMOD_GUI) && (key.mod & SDL_KMOD_CTRL);
#else
    return false;
#endif
}

}  // namespace

FullScreen::FullScreen(SDL_Window* window) : window_(window), is_wanted_(is_on()) {}

bool FullScreen::set(bool on) {
    if (on == is_wanted_) return true;
    if (!SDL_SetWindowFullscreen(window_, on)) return false;
    is_wanted_ = on;
    return true;
}

bool FullScreen::handle_event(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            if (!is_our_key(event.key)) return is_system_key(event.key);
            if (!event.key.repeat) set(!is_wanted_);
            return true;
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
            is_wanted_ = is_on();
            is_pointer_moved_ = true;
            if (on_change) on_change(is_wanted_);
            return false;
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_WHEEL: is_pointer_moved_ = true; return false;
        default: return false;
    }
}

// The setup kit's menu shows and hides the pointer too, so what it is now is asked of SDL.
void FullScreen::step(uint64_t now_ns) {
    if (is_pointer_moved_) {
        is_pointer_moved_ = false;
        pointer_moved_at_ = now_ns;
        if (!SDL_CursorVisible()) SDL_ShowCursor();
    } else if (is_on() && now_ns - pointer_moved_at_ >= kPointerStays && SDL_CursorVisible()) {
        SDL_HideCursor();
    }
}

}  // namespace msr::gfx
