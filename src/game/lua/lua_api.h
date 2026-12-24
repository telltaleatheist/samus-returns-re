// The way into the game's Lua. Include this one, never Lua's own headers: without the game's configuration a number is a
// double, and the program doesn't link.
#pragma once
#include "game/lua/lua_config.h"
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
