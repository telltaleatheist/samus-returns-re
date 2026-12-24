#include "game/engine/main_loop.h"

#include "game/engine/game_clock.h"
#include "game/engine/system_steps.h"
#include "platform/system/close_request.h"

namespace msr::game {

MainLoop g_main_loop = {.m_exit = false, .m_sleeping = false, .m_in_home_menu = false, .m_home_allowed = true,
                        .m_home_allowed_next = false, .m_show_home_refused = false, .m_frame = nullptr,
                        .m_home_refused = nullptr, .m_before_sleep = nullptr};

namespace {

constexpr float kStepAfterHome = 0x1.10cb2ap-5f;   // 0.0333, at 0x001131A0

// The original asks the system twice, for closing (0x002FDF4C) and for turning off (0x002FE1D8).
bool must_close() {
    return close_requested();
}

void finish_drawing() {
    if (gpu_commands_are_running())
        finish_gpu_commands();
    wait_for_both_screens();
}

}  // namespace

void set_frame_function(FrameFunction frame) {
    g_main_loop.m_frame = frame;
}

void set_before_sleep(Callback callback) {
    g_main_loop.m_before_sleep = callback;
}

void set_home_refused(Callback callback) {
    g_main_loop.m_home_refused = callback;
}

void allow_home(bool allowed, bool show_refused) {
    if (allowed) {
        g_main_loop.m_home_allowed_next = true;
        g_main_loop.m_show_home_refused = false;
    } else {
        g_main_loop.m_home_allowed = false;
        g_main_loop.m_home_allowed_next = false;
        g_main_loop.m_show_home_refused = show_refused;
    }
}

bool answer_home_press(bool asked, uint32_t kind) {
    MainLoop& loop = g_main_loop;
    bool allowed = false;
    if (asked && !loop.m_exit && kind == 1) {
        allowed = loop.m_home_allowed;
        if (loop.m_show_home_refused && !allowed && loop.m_home_refused)
            loop.m_home_refused();
    }
    forget_home_press();
    return allowed;
}

void run_main_loop(FrameFunction frame, const std::function<void()>& wait_for_step) {
    MainLoop& loop = g_main_loop;
    set_frame_function(frame);
    while (loop.m_frame && !loop.m_exit) {
        // FIX (A): the original waits while it shows the picture (0x00156450).
        if (wait_for_step)
            wait_for_step();
        loop.m_frame();
        loop.m_exit = must_close();
        if (loop.m_exit)
            continue;
        if (sleep_is_asked()) {
            if (loop.m_sleeping) {
                if (loop.m_before_sleep)
                    loop.m_before_sleep();
                answer_sleep();
                wait_for_wake();
            }
            continue;
        }
        if (home_is_pressed() && loop.m_home_allowed) {
            finish_drawing();
            g_clock->m_next_delta = kStepAfterHome;
            loop.m_in_home_menu = true;
            open_home_menu();
            if (must_close())
                loop.m_exit = true;
            loop.m_in_home_menu = false;
        }
        forget_home_press();
        if (loop.m_home_allowed_next) {
            loop.m_home_allowed_next = false;
            loop.m_home_allowed = true;
        }
        if (loop.m_exit || !jump_is_asked())
            continue;
        forbid_sleep();
        jump();
        if (must_close()) {
            loop.m_exit = true;
            close_game();
        } else {
            allow_sleep();
        }
    }
    close_game();
}

void close_game() {
    if (g_main_loop.m_before_sleep)
        g_main_loop.m_before_sleep();
    stop_player();
    finish_drawing();
    close_graphics();
    leave_to_system();
}

}  // namespace msr::game
