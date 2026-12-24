// The game's functions that scripts call: a list for each of the five tables scripts know them by, in the original's order
// and with its addresses. docs/lua.md, "Native functions".
//
// One that isn't ported is in its list by name. Calling it reports it, once, and gives the script nothing back, so it
// reads nil where the original would give a value.
#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "game/lua/lua_api.h"

namespace msr::script {

struct Native {
    const char* name;
    uint32_t address;                   // the original's
    lua_CFunction function = nullptr;   // ours, once it is ported
};

struct NativeTable {
    const char* name;
    const std::vector<Native>* functions;
};

extern const std::vector<Native> kGameNatives, kGuiNatives, kBlackboardNatives, kProfileBlackboardNatives, kVolatileBlackboardNatives;
extern const std::vector<Native> kDisplayObjectMethods;

// The five tables, in the order they are registered.
std::span<const NativeTable> native_tables();

// Makes a global table of them, or adds them to the table on top of the stack when `name` is null.
void add_natives(lua_State* L, const char* name, const std::vector<Native>& natives);

}  // namespace msr::script
