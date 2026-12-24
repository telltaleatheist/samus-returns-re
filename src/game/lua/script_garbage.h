// The engine's part in Lua's garbage collection.
#pragma once
#include "game/lua/lua_api.h"

namespace msr::lua {

extern lua_State* g_state;   // @ 0x00706390. The one all scripts run in

}  // namespace msr::lua

namespace msr::game {

void collect_script_garbage();   // @ 0x0015C2D4: one step of the collector, called every frame

}  // namespace msr::game
