// How the game makes its one Lua state. Addresses are code.bin's, USA version 0.
#pragma once
#include <cstddef>
#include "game/lua/lua_api.h"

namespace msr::lua {

// The functions the engine gives Lua, set at 0x10C450 before the state is made.
struct Hooks {
    void* (*reallocate)(void* block, size_t size);   // 0x75AAC0; size is never 0. Null when there is no memory
    void (*release)(void* block);                    // 0x75AAC4; the block may be null
    void (*print)(const char* text);                 // 0x75AAC8; print calls it for each piece it writes
};
extern Hooks hooks;

// luaL_newstate @ 0x1142C8. Null when there is no memory.
lua_State* new_state();

// luaL_openlibs @ 0x1142F4: base with coroutine, table, string and math. No io, os, debug or package.
void open_libraries(lua_State* L);

}  // namespace msr::lua
