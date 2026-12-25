// The menus' own type of object in scripts: a widget, whose properties and functions are reached by name. docs/lua.md,
// "Object types".
#include <string>

#include "game/base/named_values.h"
#include "game/menus/display_object.h"
#include "game/reflection/class.h"
#include "game/script/arguments.h"
#include "game/script/natives.h"
#include "game/script/object_types.h"

namespace msr::script {
namespace {

using game::CallAnswer;
using game::CallArguments;
using game::CDisplayObject;

// The object of the argument, which is of the menus' type or an error. Null when it is gone.
CDisplayObject* check_widget(lua_State* L, int argument) {
    const auto* const held = static_cast<const ObjectRef*>(luaL_checkudata(L, argument, kDisplayObjectType));
    return static_cast<CDisplayObject*>(held->get());
}

// FIX (A): called by hand on something else, this and is_same read through null in the original.
// @ 0x0022D3F4
int release(lua_State* L) {
    if (lua_type(L, 1) == LUA_TUSERDATA) static_cast<ObjectRef*>(luaL_checkudata(L, 1, kDisplayObjectType))->clear();
    return 0;
}

// @ 0x0022D2E0
int is_same(lua_State* L) {
    const CDisplayObject* const a = lua_type(L, 1) == LUA_TUSERDATA ? check_widget(L, 1) : nullptr;
    const CDisplayObject* const b = lua_type(L, 2) == LUA_TUSERDATA ? check_widget(L, 2) : nullptr;
    if (!a || !b) return luaL_error(L, "DisplayObject has been deleted!");
    lua_pushboolean(L, a == b);
    return 1;
}

// What a script gave to a function, from its second value on: a vector as three numbers, and other values left out. False at
// the 16th, where the original gives up. @ 0x00228618
bool read_call(lua_State* L, CallArguments& out) {
    constexpr int kMost = 16;
    for (int i = 0; i < kMost; ++i) {
        const int argument = 2 + i;
        switch (lua_type(L, argument)) {
            case LUA_TNONE: return true;
            case LUA_TBOOLEAN: out.values.emplace_back(check_boolean(L, argument)); break;
            case LUA_TNUMBER: out.values.emplace_back(luaL_checknumber(L, argument)); break;
            case LUA_TSTRING: out.values.emplace_back(luaL_checkstring(L, argument)); break;
            case LUA_TUSERDATA:
                if (const auto* v = static_cast<const Vector3*>(userdata_of(L, argument, kVectorType))) {
                    for (const float part : {v->x, v->y, v->z}) out.values.emplace_back(part);
                } else {
                    const void* held = userdata_of(L, argument, kObjectType);
                    if (!held) held = userdata_of(L, argument, kDisplayObjectType);
                    if (!held) break;
                    // FIX (A): the original takes an object that is no widget for one.
                    CTypedObject* const object = static_cast<const ObjectRef*>(held)->get();
                    out.values.emplace_back(object && is_a(*object, &CDisplayObject::s_class) ? static_cast<CDisplayObject*>(object) : nullptr);
                }
                break;
            default: break;
        }
    }
    return false;
}

void push_table(lua_State* L, std::initializer_list<std::pair<const char*, float>> values) {
    lua_createtable(L, 0, 0);
    for (const auto& [name, value] : values) {
        lua_pushnumber(L, value);
        lua_setfield(L, -2, name);
    }
}

// How many values the script gets.
int push_answer(lua_State* L, const CallAnswer& answer) {
    if (std::holds_alternative<game::NoAnswer>(answer)) return 0;
    if (const auto* on = std::get_if<bool>(&answer))
        lua_pushboolean(L, *on);
    else if (const auto* whole = std::get_if<int32_t>(&answer))
        lua_pushinteger(L, *whole);
    else if (const auto* at = std::get_if<Vector2>(&answer))
        push_table(L, {{"x", at->x}, {"y", at->y}});
    else if (const auto* box = std::get_if<game::Box>(&answer))
        push_table(L, {{"x0", box->m_smallest.x}, {"y0", box->m_smallest.y}, {"x1", box->m_largest.x}, {"y1", box->m_largest.y}});
    else if (const auto* widget = std::get_if<CDisplayObject*>(&answer))
        push_widget(L, **widget);
    return 1;   // for WhatIsOnTop nothing was pushed
}

// With too many arguments the function isn't called, only asked whether it is there. @ 0x00239C68
int call_function(lua_State* L) {
    const char* const name = lua_tostring(L, lua_upvalueindex(1));
    luaL_checktype(L, 1, LUA_TUSERDATA);
    CDisplayObject* const widget = check_widget(L, 1);
    if (!widget) return 0;
    CallArguments arguments;
    const bool fit = read_call(L, arguments);
    return push_answer(L, widget->call(name_hash(name), fit ? &arguments : nullptr));
}

// Sets a property. A vector is taken, but no property is one. @ 0x00239544
int set_field(lua_State* L) {
    if (lua_type(L, 1) != LUA_TUSERDATA) return 0;
    CDisplayObject* const widget = check_widget(L, 1);
    if (!widget) return luaL_error(L, "DisplayObject has been deleted!");
    const StringId name(luaL_checkstring(L, 2));
    NamedValues values;
    switch (lua_type(L, 3)) {
        case LUA_TBOOLEAN: values.set(name, check_boolean(L, 3)); break;
        case LUA_TNUMBER: values.set(name, luaL_checknumber(L, -1)); break;
        case LUA_TSTRING: values.set(name, luaL_checkstring(L, 3)); break;
        case LUA_TUSERDATA: return userdata_of(L, 3, kVectorType) ? 0 : luaL_error(L, "Invalid user type assignment");
        default: return luaL_error(L, "Unknown type");
    }
    widget->set_properties(values);
    return 0;
}

// A property's value, or a function to call. Nothing for a widget that is gone. @ 0x00238EBC
int get_field(lua_State* L) {
    if (lua_type(L, 1) != LUA_TUSERDATA) return 0;
    CDisplayObject* const widget = check_widget(L, 1);
    if (!widget) return 0;
    const StringId name(luaL_checkstring(L, 2));
    NamedValues found;
    widget->get_property(name.hash(), found);
    if (const NamedValues::Entry* const entry = found.find(name.hash())) {
        float number = 0;
        bool on = false;
        String text;
        switch (entry->kind) {
            case 'b':
                found.get(name.hash(), &on);
                lua_pushboolean(L, on);
                return 1;
            // FIX (A): a whole number (ScreenIdx, GlobalScreenIdx) the original looks for as a float, doesn't find, and
            // gives the script what was in that memory before.
            case 'i':
            case 'f':
                found.get_number(name, &number);
                lua_pushnumber(L, number);
                return 1;
            case 's':
                found.get(name.hash(), &text);
                lua_pushstring(L, text.c_str());
                return 1;
            default: return 1;
        }
    }
    if (!std::holds_alternative<game::NoAnswer>(widget->call(name.hash(), nullptr))) {
        lua_pushstring(L, name.c_str());
        lua_pushcclosure(L, call_function, 1);
        return 1;
    }
    return luaL_error(L, "DisplayObject '%s' [%s]. Property '%s' not found", widget->m_name.c_str(), widget->get_class()->name, name.c_str());
}

}  // namespace

// 0x006C6BA4
const std::vector<Native> kDisplayObjectMethods = {
    {"__gc", 0x22D3F4, release}, {"__eq", 0x22D2E0, is_same}, {"__newindex", 0x239544, set_field}, {"__index", 0x238EBC, get_field}};

void add_display_object_type(lua_State* L) {
    luaL_newmetatable(L, kDisplayObjectType);
    add_natives(L, nullptr, kDisplayObjectMethods);
    lua_setfield(L, LUA_GLOBALSINDEX, kDisplayObjectType);
}

}  // namespace msr::script
