#include "app/run_game.h"

#include <SDL3/SDL.h>

#include "crt/arm_float.h"
#include "game/engine/frame.h"
#include "game/engine/game_clock.h"
#include "game/engine/main_loop.h"
#include "game/engine/system_steps.h"
#include "game/lua/script_garbage.h"
#include "game/lua/lua_state.h"
#include "platform/clock/step_wait.h"
#include "platform/system/close_request.h"

namespace msr {

RunResult run_game(uint32_t frames) {
    crt::set_game_float_mode();

    // From the original's start-up (0x001096C0), in its order: the scripts' Lua (without a script host yet), the clock, the
    // loop's callbacks.
    lua::g_state = lua::new_state();
    if (!lua::g_state)
        return {0, 0.0f};
    lua::open_libraries(lua::g_state);
    game::GameClock clock;
    game::g_clock = &clock;
    clock.restart();
    game::set_home_refused(game::show_home_refused);
    game::set_before_sleep(game::wait_for_save);

    StepPacer pacer;
    const StepHost host = {.now_ns = SDL_GetTicksNS, .rest = SDL_DelayNS, .show_again = nullptr};
    game::run_main_loop(game::run_frame, [&] {
        wait_for_step(pacer, host);
        if (pacer.steps_taken() == frames)
            request_close();
    });
    game::g_clock = nullptr;
    lua_close(lua::g_state);
    lua::g_state = nullptr;
    return {static_cast<uint32_t>(pacer.steps_taken()), clock.m_total};
}

}  // namespace msr
