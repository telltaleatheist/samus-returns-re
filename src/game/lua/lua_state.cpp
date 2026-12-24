#include "game/lua/lua_state.h"

#include <cstdio>
#include <cstdlib>

namespace msr::lua {
namespace {

// Until the engine sets its own. FIX (A): a block bigger than the 3DS's memory is refused, as the original's heap has to:
// a damaged chunk can ask for one.
constexpr size_t kLargestBlock = 128u << 20;

void* default_reallocate(void* block, size_t size) {
    return size > kLargestBlock ? nullptr : std::realloc(block, size);
}

void default_release(void* block) { std::free(block); }

// The game's own only formats the text into a buffer that nothing shows (0x12E6FC).
void default_print(const char*) {}

// l_alloc @ 0x12E638
void* allocate(void*, void* block, size_t, size_t size) {
    if (size != 0)
        return hooks.reallocate(block, size);
    hooks.release(block);
    return nullptr;
}

// panic @ 0x12E5D8. The program exits after it, as in stock.
int panic(lua_State* L) {
    std::fprintf(stderr, "PANIC: unprotected error in call to Lua API (%s)\n", lua_tostring(L, -1));
    return 0;
}

// luaB_print @ 0x220450: stock, but writing through the hook.
int print(lua_State* L) {
    const int count = lua_gettop(L);
    lua_getglobal(L, "tostring");
    for (int i = 1; i <= count; ++i) {
        lua_pushvalue(L, -1);
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        const char* text = lua_tostring(L, -1);
        if (text == nullptr)
            return luaL_error(L, LUA_QL("tostring") " must return a string to " LUA_QL("print"));
        if (i > 1)
            hooks.print("\t");
        hooks.print(text);
        lua_pop(L, 1);
    }
    hooks.print("\n");
    return 0;
}

// The original's base library registers its print itself. Setting it right after gives the same table: the key is there.
int open_base(lua_State* L) {
    const int results = luaopen_base(L);
    lua_pushcfunction(L, print);
    lua_setglobal(L, "print");
    return results;
}

// 0x6C8274
constexpr luaL_Reg kLibraries[] = {
    {"", open_base},
    {LUA_TABLIBNAME, luaopen_table},
    {LUA_STRLIBNAME, luaopen_string},
    {LUA_MATHLIBNAME, luaopen_math},
};

}  // namespace

Hooks hooks = {default_reallocate, default_release, default_print};

lua_State* new_state() {
    lua_State* L = lua_newstate(allocate, nullptr);
    if (L != nullptr)
        lua_atpanic(L, panic);
    return L;
}

void open_libraries(lua_State* L) {
    for (const luaL_Reg& library : kLibraries) {
        lua_pushcfunction(L, library.func);
        lua_pushstring(L, library.name);
        lua_call(L, 1, 0);
    }
}

}  // namespace msr::lua
