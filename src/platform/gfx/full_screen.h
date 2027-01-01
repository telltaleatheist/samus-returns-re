// The window over the whole screen, and the mouse pointer there. docs/renderer.md, "The whole screen".
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>

namespace msr::gfx {

class FullScreen {
public:
    explicit FullScreen(SDL_Window* window);
    // As large as the desktop, whose own size stays, or back to the window's size and place. The window may have it only some time later. False: the system refuses.
    bool set(bool on);
    bool is_wanted() const { return is_wanted_; }
    // Alt + Enter. True: the event was for this, and for nothing else.
    bool handle_event(const SDL_Event& event);
    void step(uint64_t now_ns);   // at each picture
    std::function<void(bool on)> on_change;   // the window has become so, whoever asked: a key, the menu or the system's own button

    static constexpr uint64_t kPointerStays = 3'000'000'000;   // after it was last moved

private:
    bool is_on() const { return SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN; }

    SDL_Window* window_;
    bool is_wanted_;
    bool is_pointer_moved_ = true;
    uint64_t pointer_moved_at_ = 0;
};

}  // namespace msr::gfx
