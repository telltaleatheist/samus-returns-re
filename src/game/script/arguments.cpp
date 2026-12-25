#include "game/script/arguments.h"

#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "game/lua/lua_api.h"
#include "game/reflection/class.h"
#include "game/script/object_types.h"

namespace msr::script {

void Properties::set(const StringId& name, Held value) {
    for (auto& [known, held] : values)
        if (known == name) {
            held = std::move(value);
            return;
        }
    values.emplace_back(name, std::move(value));
}

bool check_boolean(lua_State* L, int argument) {
    const bool value = lua_toboolean(L, argument);
    if (!value && lua_type(L, argument) != LUA_TBOOLEAN)
        luaL_typerror(L, argument, lua_typename(L, LUA_TBOOLEAN));
    return value;
}

const Vector3& check_vector(lua_State* L, int argument) {
    luaL_checktype(L, argument, LUA_TUSERDATA);
    return *static_cast<const Vector3*>(luaL_checkudata(L, argument, kVectorType));
}

CTypedObject* check_object(lua_State* L, int argument) {
    if (lua_type(L, argument) != LUA_TUSERDATA)
        return nullptr;
    return static_cast<const ObjectRef*>(luaL_checkudata(L, argument, kObjectType))->get();
}

// FIX (A): the original keeps 256 bytes of a text, and one that long loses its end.
constexpr size_t kLongestText = 255;

void read_properties(lua_State* L, Properties* out, int argument) {
    if (lua_type(L, argument) != LUA_TTABLE)
        return;
    lua_pushvalue(L, argument);
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        const char* const text = luaL_checkstring(L, -2);
        const StringId name(text);
        if (lua_isnumber(L, -1)) {
            const bool whole = !std::strchr(lua_tostring(L, -1), '.');
            if (*text != 'f' && whole)
                out->set(name, static_cast<int32_t>(luaL_checkinteger(L, -1)));
            else
                out->set(name, luaL_checknumber(L, -1));
        } else if (lua_isstring(L, -1)) {
            out->set(name, std::string(luaL_checkstring(L, -1)).substr(0, kLongestText));
        } else if (lua_type(L, -1) == LUA_TBOOLEAN) {
            out->set(name, check_boolean(L, -1));
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

void set_fields(CTypedObject& object, const Properties& properties) {
    for (const auto& [name, held] : properties.values) {
        if (const auto* number = std::get_if<float>(&held))
            set_by_name(object, name, *number);
        else if (const auto* whole = std::get_if<int32_t>(&held))
            set_by_name(object, name, *whole);
        else if (const auto* on = std::get_if<bool>(&held))
            set_by_name(object, name, *on);
        else if (const auto* text = std::get_if<std::string>(&held))
            set_by_name(object, name, text->c_str());
    }
}

namespace {

// The values of a table, in the order lua_next gives them. Nothing for what is no table.
template <class T, class Read> void read_list(lua_State* L, int argument, void* out, Read read) {
    auto& list = *static_cast<std::vector<T>*>(out);
    if (lua_type(L, argument) != LUA_TTABLE)
        return;
    lua_pushnil(L);
    while (lua_next(L, argument)) {
        list.push_back(read());
        lua_pop(L, 1);
    }
}

}  // namespace

bool arguments::read(lua_State* L, int first, bool more_allowed, const char* format, void* const* out) {
    bool optional = false;
    int last = 0;   // the argument the last letter stood for
    for (int next = first + 1; *format; ++format) {
        if (optional && lua_type(L, next) == LUA_TNONE)
            return true;
        last = next;
        switch (*format) {
            case '|': optional = true; continue;
            case '_': break;
            case 'f': *static_cast<float*>(*out++) = luaL_checknumber(L, next); break;
            case 'd': *static_cast<double*>(*out++) = crt::to_f64(luaL_checknumber(L, next)); break;
            case 'i': *static_cast<int32_t*>(*out++) = static_cast<int32_t>(luaL_checkinteger(L, next)); break;
            case 'b': *static_cast<bool*>(*out++) = check_boolean(L, next); break;
            case 's': *static_cast<const char**>(*out++) = luaL_checkstring(L, next); break;
            case 'v': *static_cast<Vector3*>(*out++) = check_vector(L, next); break;
            case 'o': *static_cast<CTypedObject**>(*out++) = check_object(L, next); break;
            case 't': read_properties(L, static_cast<Properties*>(*out++), next); break;
            case 'S':
                read_list<std::string>(L, next, *out++, [L] { return std::string(lua_isstring(L, -1) ? luaL_checkstring(L, -1) : ""); });
                break;
            case 'B':
                read_list<bool>(L, next, *out++, [L] { return lua_type(L, -1) == LUA_TBOOLEAN && check_boolean(L, -1); });
                break;
            case 'F':
                read_list<float>(L, next, *out++, [L] { return lua_isnumber(L, -1) ? luaL_checknumber(L, -1) : 0.0f; });
                break;
            case 'I':
                read_list<int32_t>(L, next, *out++, [L] {
                    return lua_isnumber(L, -1) ? crt::to_s32(luaL_checknumber(L, -1)) : 0;
                });
                break;
            default: return false;
        }
        ++next;
    }
    return more_allowed || lua_gettop(L) == last;
}

std::vector<HeldValue> read_held(lua_State* L, int argument, const char* format) {
    std::vector<HeldValue> values;
    for (; *format; ++format) {
        switch (*format) {
            case 'b': values.emplace_back(check_boolean(L, argument++)); break;
            case 'f': values.emplace_back(luaL_checknumber(L, argument++)); break;
            case 'i': values.emplace_back(static_cast<int32_t>(luaL_checkinteger(L, argument++))); break;
            case 's': values.emplace_back(std::string(luaL_checkstring(L, argument++))); break;
            default: break;
        }
    }
    return values;
}

void push_held(lua_State* L, const std::vector<HeldValue>& values) {
    for (const HeldValue& value : values) {
        if (const auto* number = std::get_if<float>(&value))
            lua_pushnumber(L, *number);
        else if (const auto* whole = std::get_if<int32_t>(&value))
            lua_pushinteger(L, *whole);
        else if (const auto* on = std::get_if<bool>(&value))
            lua_pushboolean(L, *on);
        else
            lua_pushstring(L, std::get<std::string>(value).c_str());
    }
}

int push_values(lua_State* L, std::initializer_list<ScriptValue> values) {
    for (const ScriptValue& value : values) {
        if (const auto* number = std::get_if<float>(&value))
            lua_pushnumber(L, *number);
        else if (const auto* whole = std::get_if<int32_t>(&value))
            lua_pushinteger(L, *whole);
        else if (const auto* on = std::get_if<bool>(&value))
            lua_pushboolean(L, *on);
        else if (const auto* text = std::get_if<const char*>(&value))
            lua_pushstring(L, *text);
        else if (const auto* vector = std::get_if<Vector3>(&value))
            push_vector(L, *vector);
        else
            push_properties(L, *std::get<const Properties*>(value));
    }
    return static_cast<int>(values.size());
}

void push_vector(lua_State* L, const Vector3& value) {
    new (lua_newuserdata(L, sizeof(Vector3))) Vector3(value);
    luaL_getmetatable(L, kVectorType);
    lua_setmetatable(L, -2);
}

static void push(lua_State* L, CTypedObject& object, const char* type) {
    new (lua_newuserdata(L, sizeof(ObjectRef))) ObjectRef(&object);
    luaL_getmetatable(L, type);
    lua_setmetatable(L, -2);
}

void push_object(lua_State* L, CTypedObject& object) { push(L, object, kObjectType); }
void push_widget(lua_State* L, CTypedObject& widget) { push(L, widget, kDisplayObjectType); }

void push_properties(lua_State* L, const Properties& properties) {
    lua_createtable(L, 0, 0);
    for (const auto& [name, held] : properties.values) {
        if (const auto* number = std::get_if<float>(&held))
            lua_pushnumber(L, *number);
        else if (const auto* whole = std::get_if<int32_t>(&held))
            lua_pushnumber(L, static_cast<float>(*whole));
        else if (const auto* on = std::get_if<bool>(&held))
            lua_pushboolean(L, *on);
        else if (const auto* vector = std::get_if<Vector3>(&held))
            push_vector(L, *vector);
        else
            lua_pushstring(L, std::get<std::string>(held).c_str());
        lua_setfield(L, -2, name.c_str());
    }
}

}  // namespace msr::script
