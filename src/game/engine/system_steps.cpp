#include "game/engine/system_steps.h"

#include "game/engine/saving.h"

namespace msr::game {

bool sleep_is_asked() { return false; }
void answer_sleep() {}
void wait_for_wake() {}
bool home_is_pressed() { return false; }
void open_home_menu() {}
void forget_home_press() {}
bool jump_is_asked() { return false; }
void jump() {}
void allow_sleep() {}
void forbid_sleep() {}

bool gpu_commands_are_running() { return false; }
void finish_gpu_commands() {}
void wait_for_both_screens() {}

void wait_for_save() { saving().finish(); }

void stop_player() {}
void close_graphics() {}
void leave_to_system() {}

}  // namespace msr::game
