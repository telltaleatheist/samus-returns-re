// The types the game adds to its scripts' Lua: V3D, a vector of three floats, and a pointer to an object of the game,
// whose fields and functions scripts reach by name. docs/lua.md, "Object types".
#pragma once
#include "game/lua/lua_api.h"

namespace msr::script {

inline constexpr char kVectorType[] = "base::math::CVector3D";
inline constexpr char kObjectType[] = "__TypedObjectType";
inline constexpr char kDisplayObjectType[] = "__DisplayObjectType";

// The userdata, or null when it isn't of that type: luaL_checkudata without the error. A value without a metatable costs
// two values of the stack, because the original always drops the two metatables it would have compared. @ 0x001A3794
void* userdata_of(lua_State* L, int index, const char* type);

void add_vector_type(lua_State* L);           // the metatable (0x006C829C) and the global V3D. @ 0x00114384
void add_display_object_type(lua_State* L);   // the metatable alone (0x006C6BA4): its methods aren't ported. @ 0x00114490
void add_object_type(lua_State* L);           // the metatable (0x006C6B0C). @ 0x0011443C

}  // namespace msr::script
