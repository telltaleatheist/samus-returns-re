#include "game/script/natives.h"

#include <string>
#include <unordered_set>

#include "game/reflection/class.h"
#include "game/script/object_types.h"
#include "game/script/report.h"

namespace msr::script {

std::function<void(const Report&)> on_report;

void report(Report::Kind kind, std::string name, std::string detail, uint32_t address) {
    if (on_report)
        on_report({kind, std::move(name), std::move(detail), address});
}

namespace {

// Stands in for every native function that isn't ported; which one it is comes with it.
int not_ported(lua_State* L) {
    static std::unordered_set<const Native*> told;
    const auto* native = static_cast<const Native*>(lua_touserdata(L, lua_upvalueindex(1)));
    if (told.insert(native).second)
        report(Report::kNotPorted, std::string(lua_tostring(L, lua_upvalueindex(2))) + "." + native->name, {}, native->address);
    return 0;
}

}  // namespace

void add_natives(lua_State* L, const char* name, const std::vector<Native>& natives) {
    std::vector<luaL_Reg> list;
    for (const Native& native : natives)
        list.push_back({native.name, native.function ? native.function : not_ported});
    list.push_back({nullptr, nullptr});
    luaL_register(L, name, list.data());
    for (const Native& native : natives) {
        if (native.function)
            continue;
        lua_pushlightuserdata(L, const_cast<Native*>(&native));
        lua_pushstring(L, name ? name : kDisplayObjectType);
        lua_pushcclosure(L, not_ported, 2);
        lua_setfield(L, -2, native.name);
    }
}

std::span<const NativeTable> native_tables() {
    static const NativeTable tables[] = {
        {"Game", &kGameNatives},                               // 0x00114368
        {"Blackboard", &kBlackboardNatives},                   // 0x00114414
        {"VolatileBlackboard", &kVolatileBlackboardNatives},   // 0x0011450C
        {"ProfileBlackboard", &kProfileBlackboardNatives},     // 0x001144E4
        {"GUI", &kGuiNatives},                                 // 0x00114350
    };
    return tables;
}

// FIX (A): called by hand on something else it reads through null in the original. @ 0x0022D3F4
static int release_widget(lua_State* L) {
    if (lua_type(L, 1) == LUA_TUSERDATA) static_cast<ObjectRef*>(luaL_checkudata(L, 1, kDisplayObjectType))->clear();
    return 0;
}

// 0x006C6BA4
const std::vector<Native> kDisplayObjectMethods = {
    {"__gc", 0x22D3F4, release_widget}, {"__eq", 0x22D2E0}, {"__newindex", 0x239544}, {"__index", 0x238EBC}};

void add_display_object_type(lua_State* L) {
    luaL_newmetatable(L, kDisplayObjectType);
    add_natives(L, nullptr, kDisplayObjectMethods);
    lua_setfield(L, LUA_GLOBALSINDEX, kDisplayObjectType);
}

}  // namespace msr::script
