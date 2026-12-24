#include "game/lua/script_garbage.h"

namespace msr::lua {

lua_State* g_state = nullptr;

}  // namespace msr::lua

namespace msr::game {

void collect_script_garbage() {
    lua_gc(lua::g_state, LUA_GCSTEP, 1);
}

}  // namespace msr::game
