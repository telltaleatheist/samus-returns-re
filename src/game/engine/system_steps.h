// What the main loop asks of the 3DS's system and isn't ported: each a function with the original's address, that does
// nothing or answers for a console nobody touches. A PC has no HOME menu and no lid; the loop keeps their places.
#pragma once

namespace msr::game {

bool sleep_is_asked();         // 0x00101380: the lid is shut
void answer_sleep();           // 0x002FEA18
void wait_for_wake();          // 0x002FE768 on the event at 0x00704B2C
bool home_is_pressed();        // 0x00100B88
void open_home_menu();         // 0x0010052C: returns when the player is back
void forget_home_press();      // 0x001009FC
bool jump_is_asked();          // 0x00101D6C: another program is to start, or this one again
void jump();                   // 0x00101C60
void allow_sleep();            // 0x002FD788
void forbid_sleep();           // 0x002FD758

bool gpu_commands_are_running();   // 0x00140950
void finish_gpu_commands();        // 0x00159738, 0x0017C4A4 and 0x00159790
void wait_for_both_screens();      // 0x0015982C with 0x402

// The two callbacks the start-up hands the loop.
void show_home_refused();      // 0x00113BC4
void wait_for_save();          // 0x0011FAF0: a save being written is finished first

void stop_player();            // 0x00152090 on the object at *0x0076F310
void close_graphics();         // from 0x00151604 to 0x0015163C: two events, the command memory (+0x14), the GPU
void leave_to_system();        // 0x00100D4C

}  // namespace msr::game
