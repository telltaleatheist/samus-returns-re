// Something of ours that may lie over all the rest: SDL's events come to it first, and while it is open the game stands still.
#pragma once
#include <SDL3/SDL.h>

#include "platform/gfx/game_window.h"

namespace msr {

class OverGame {
public:
    virtual ~OverGame() = default;
    virtual void handle_event(const SDL_Event& event) = 0;   // and hands on to the game what is the game's
    virtual void step() = 0;                                 // once a step, after its events
    virtual bool holds_game() const = 0;
    virtual void draw(gfx::GameWindow& window) = 0;          // over the picture, each time that it is put together
    virtual void open() = 0;                                 // as the pause menu's "controls" asks
    virtual bool took_new_controls() = 0;                    // since it was asked before
};

}  // namespace msr
