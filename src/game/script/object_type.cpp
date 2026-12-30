#include <cstring>
#include <string>
#include <vector>

#include "game/base/memory_stream.h"
#include "game/reflection/class.h"
#include "game/script/arguments.h"
#include "game/script/object_types.h"
#include "game/script/report.h"

namespace msr::script {
namespace {

ObjectRef* reference(lua_State* L, int argument) {
    return lua_type(L, argument) == LUA_TUSERDATA ? static_cast<ObjectRef*>(luaL_checkudata(L, argument, kObjectType)) : nullptr;
}

// FIX (A): called by hand on something else, this and is_same read through null in the original.
// @ 0x0022A4F0
int release(lua_State* L) {
    if (ObjectRef* object = reference(L, 1))
        object->clear();
    return 0;
}

// @ 0x0022A3DC
int is_same(lua_State* L) {
    const CTypedObject* a = check_object(L, 1);
    const CTypedObject* b = check_object(L, 2);
    if (!a || !b)
        return luaL_error(L, "TypedObject has been deleted!");
    lua_pushboolean(L, a == b);
    return 1;
}

void push_value(lua_State* L, const Value& value) {
    if (const auto* number = std::get_if<float>(&value))
        lua_pushnumber(L, *number);
    else if (const auto* whole = std::get_if<int32_t>(&value))
        lua_pushnumber(L, static_cast<float>(*whole));
    else if (const auto* on = std::get_if<bool>(&value))
        lua_pushboolean(L, *on);
    else if (const auto* vector = std::get_if<Vector3>(&value))
        push_vector(L, *vector);
    else
        lua_pushstring(L, std::get<const char*>(value) ? std::get<const char*>(value) : "");
}

// A truth value takes a byte, a number four, a text its length and one more. In 0x00228618
void write_value(MemoryStream& to, const Value& value) {
    if (const auto* const on = std::get_if<bool>(&value)) to.fill(*on, 1);
    else if (const auto* const text = std::get_if<const char*>(&value)) to.write(*text, uint32_t(std::strlen(*text)) + 1);
    else if (const auto* const number = std::get_if<float>(&value)) to.write(number, sizeof *number);
}

// Calls a function of the object. The original writes the arguments to a stream that the function reads as it likes
// (0x00228618). Ours does so for a component's functions that read an actor file's values too; the others have them by type, so for
// those they must be what the function was registered with, or more. @ 0x00234FD0
int call_function(lua_State* L) {
    constexpr int kMost = 16;
    const char* name = luaL_checkstring(L, lua_upvalueindex(1));
    luaL_checktype(L, 1, LUA_TUSERDATA);
    CTypedObject* const object = check_object(L, 1);
    if (!object)
        return 0;
    std::vector<Value> given;
    int objects = 0;
    CTypedObject* last = nullptr;
    for (int argument = 2; lua_type(L, argument) != LUA_TNONE; ++argument) {
        if (argument == 2 + kMost - 1)   // the original gives up at its 16th, whatever follows
            return 0;
        switch (lua_type(L, argument)) {
            case LUA_TBOOLEAN: given.emplace_back(check_boolean(L, argument)); break;
            case LUA_TNUMBER: given.emplace_back(luaL_checknumber(L, argument)); break;
            case LUA_TSTRING: given.emplace_back(luaL_checkstring(L, argument)); break;
            case LUA_TUSERDATA:
                if (const auto* v = static_cast<const Vector3*>(userdata_of(L, argument, kVectorType)))
                    given.insert(given.end(), {Value(v->x), Value(v->y), Value(v->z)});
                else if (userdata_of(L, argument, kObjectType) || userdata_of(L, argument, kDisplayObjectType))
                    ++objects, last = check_object(L, argument);
                break;
            default: break;   // others are left out
        }
    }
    const CClass* const own = object->get_class();
    const Function* const function = own ? own->function(StringId(name)) : nullptr;
    if (!function)
        return 0;
    if (function->with_object && objects == 1 && given.empty()) {
        function->with_object(*object, last);
        return 0;
    }
    if (function->told && !objects) {
        MemoryStream values;
        for (const Value& each : given) write_value(values, each);
        values.move_to(0);                           // as the original's reader does by itself, 0x001D0E40
        function->told(*object, values);
        return 0;
    }
    const size_t wanted = std::strcspn(function->letters, "o");
    bool fit = given.size() >= wanted && objects <= (function->makes && function->letters[wanted] ? 1 : 0);
    for (size_t i = 0; fit && i < wanted; ++i)
        fit = letter_of(given[i]) == function->letters[i];
    if (!fit) {
        report(Report::kBadArguments, std::string(own->name) + "." + name);
        return 0;
    }
    if (function->makes) {
        CTypedObject* const made = function->makes(*object, given.data(), last);
        if (!made)
            return 0;
        push_object(L, *made);
        return 1;
    }
    const std::optional<Value> result = function->call(*object, given.data());
    if (!result)
        return 0;
    push_value(L, *result);
    return 1;
}

// @ 0x00234B7C: a field's value, or a function to call. Nothing for an object that is gone.
int get_field(lua_State* L) {
    CTypedObject* const object = check_object(L, 1);
    if (!object)
        return 0;
    const char* text = luaL_checkstring(L, 2);
    const StringId name(text);
    if (object->push_script_field(L, name))
        return 1;
    const CClass* const own = object->get_class();
    if (const Field* field = own->field(name)) {
        push_value(L, field->get(*object));
        return 1;
    }
    if (own->function(name)) {
        lua_pushstring(L, name.c_str());
        lua_pushcclosure(L, call_function, 1);
        return 1;
    }
    return luaL_error(L, "TypedObject '%s'. Property '%s' not found", own->name, text);
}

// The type a field is set as comes from its name's first letter (0x00276A54). It must be the field's own, or nothing is
// set; so the few fields whose name says something else can't be set by scripts. @ 0x00234EE0
int set_field(lua_State* L) {
    if (lua_type(L, 1) != LUA_TUSERDATA)
        return 0;
    CTypedObject* const object = check_object(L, 1);
    if (!object)
        return luaL_error(L, "TypedObject has been deleted!");
    const char* name = luaL_checkstring(L, 2);
    Value value;
    switch (*name) {
        case 'i': value = static_cast<int32_t>(luaL_checkinteger(L, 3)); break;
        case 'b': value = check_boolean(L, 3); break;
        case 'f': value = luaL_checknumber(L, 3); break;
        case 'v': value = check_vector(L, 3); break;
        case 'e':
        case 's': value = luaL_checkstring(L, 3); break;
        default: return 0;
    }
    set_by_name(*object, StringId(name), value);
    return 0;
}

}  // namespace

void add_object_type(lua_State* L) {
    constexpr luaL_Reg kMethods[] = {{"__gc", release}, {"__eq", is_same}, {"__newindex", set_field}, {"__index", get_field}, {nullptr, nullptr}};
    luaL_newmetatable(L, kObjectType);
    luaL_register(L, nullptr, kMethods);
    lua_setfield(L, LUA_GLOBALSINDEX, kObjectType);
}

}  // namespace msr::script
