// The loop around the frame function, and what the system tells it. docs/main-loop.md.
#pragma once
#include <cstdint>
#include <functional>

namespace msr::game {

using FrameFunction = bool (*)();
using Callback = void (*)();

struct MainLoop {
    bool m_exit;                     // +0x00
    bool m_sleeping;                 // +0x01, the lid is shut and the main thread is to wait
    bool m_in_home_menu;             // +0x02
    bool m_home_allowed;             // +0x03
    bool m_home_allowed_next;        // +0x04, allowed from the end of this turn of the loop
    bool m_show_home_refused;        // +0x05
    FrameFunction m_frame;           // +0x08
    Callback m_home_refused;         // +0x0C
    Callback m_before_sleep;         // +0x10, called before the loop waits for the lid, and at the end
};

extern MainLoop g_main_loop;   // @ 0x00704B00

void set_frame_function(FrameFunction frame);     // @ 0x00112F94
void set_before_sleep(Callback callback);         // @ 0x001131A8, given 0x0011FAF0: waits for a save being written
void set_home_refused(Callback callback);         // @ 0x001131B8, given 0x00113BC4: draws the sign for it
void allow_home(bool allowed, bool show_refused);   // @ 0x0016CC58

// @ 0x00127ABC. The system asks before it opens the HOME menu. `kind` is 1 for a press of the HOME button.
bool answer_home_press(bool asked, uint32_t kind);

// @ 0x00112FA4. Runs `frame` until the game is to close. `wait_for_step` comes before each frame, and may be empty.
void run_main_loop(FrameFunction frame, const std::function<void()>& wait_for_step);

void close_game();             // @ 0x00151588

}  // namespace msr::game
