// The clock of every test that plays the game itself (src/app/run_game.cpp), in place of SDL's: it goes on by as much as the game rests, so each step is due at once. CMakeLists.txt adds it.
#include <SDL3/SDL_stdinc.h>

static uint64_t now_ns = 0;
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }
