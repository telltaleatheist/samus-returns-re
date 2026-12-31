#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "crt/arm_float.h"
#include "game/script/arguments.h"
#include "game/script/object_types.h"

namespace msr::script {
namespace {

int result(lua_State* L, const Vector3& value) {
    push_vector(L, value);
    return 1;
}

// The same for what arithmetic made.
int computed(lua_State* L, const Vector3& value) {
    return result(L, {crt::canonical(value.x), crt::canonical(value.y), crt::canonical(value.z)});
}

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// A number that isn't given is the one before it. @ 0x0012DECC
int new_vector(lua_State* L) {
    const float x = luaL_optnumber(L, 1, 0);
    const float y = luaL_optnumber(L, 2, x);
    const float z = luaL_optnumber(L, 3, y);
    return result(L, {x, y, z});
}

// @ 0x00248698
int forget(lua_State*) { return 0; }

// @ 0x00227778
int to_text(lua_State* L) {
    const Vector3& v = check_vector(L, 1);
    char text[160];   // FIX (A): the original's holds 128, and three great numbers are longer
    std::snprintf(text, sizeof text, "(%.2f, %.2f, %.2f)", crt::to_f64(v.x), crt::to_f64(v.y), crt::to_f64(v.z));   // FIX (A): a NaN's sign, which some PCs print and the 3DS doesn't
    lua_pushfstring(L, "%s", text);
    return 1;
}

// @ 0x002205F4
int add(lua_State* L) {
    const Vector3 a = check_vector(L, 1), b = check_vector(L, 2);
    return computed(L, {a.x + b.x, a.y + b.y, a.z + b.z});
}

// @ 0x002209C0
int subtract(lua_State* L) {
    const Vector3 a = check_vector(L, 1), b = check_vector(L, 2);
    return computed(L, {a.x - b.x, a.y - b.y, a.z - b.z});
}

// The second value of * and /: a vector, or null for what must be a number. But userdata_of has then taken the number off
// the stack, so a vector by a number always ends in an error.
const Vector3* second_vector(lua_State* L) { return static_cast<const Vector3*>(userdata_of(L, 2, kVectorType)); }

// @ 0x002208D4: part by part, or by a number
int multiply(lua_State* L) {
    const Vector3 a = check_vector(L, 1);
    if (const Vector3* b = second_vector(L))
        return computed(L, {a.x * b->x, a.y * b->y, a.z * b->z});
    const float by = luaL_checknumber(L, 2);
    return computed(L, {a.x * by, a.y * by, a.z * by});
}

// @ 0x002206B8
int divide(lua_State* L) {
    const Vector3 a = check_vector(L, 1);
    if (const Vector3* b = second_vector(L))
        return computed(L, {a.x / b->x, a.y / b->y, a.z / b->z});
    const float by = 1.0f / luaL_checknumber(L, 2);
    return computed(L, {a.x * by, a.y * by, a.z * by});
}

// @ 0x00220A84
int negate(lua_State* L) {
    const Vector3 a = check_vector(L, 1);
    return result(L, {-a.x, -a.y, -a.z});
}

// @ 0x0024856C: equal within a small distance in each part
int equal(lua_State* L) {
    constexpr float kNear = 0.001f;   // 0x006C85A0
    const Vector3 a = check_vector(L, 1), b = check_vector(L, 2);
    const auto near = [](float p, float q) { return p - kNear <= q && q <= p + kNear; };
    lua_pushboolean(L, near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z));
    return 1;
}

// @ 0x002207AC
int dot(lua_State* L) {
    const Vector3 a = check_vector(L, 1), b = check_vector(L, 2);
    lua_pushnumber(L, crt::canonical(dot(a, b)));
    return 1;
}

// @ 0x00222F88
int cross(lua_State* L) {
    const Vector3 a = check_vector(L, 1), b = check_vector(L, 2);
    return computed(L, {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x});
}

// @ 0x00220864: the length
int mod(lua_State* L) {
    const Vector3& a = check_vector(L, 1);
    lua_pushnumber(L, crt::canonical(std::sqrt(dot(a, a))));
    return 1;
}

// @ 0x002246A0
int mod_squared(lua_State* L) {
    const Vector3& a = check_vector(L, 1);
    lua_pushnumber(L, crt::canonical(dot(a, a)));
    return 1;
}

// @ 0x00221CF4: a hair shorter than 1, and nothing for a vector of no length
int norm(lua_State* L) {
    const Vector3 a = check_vector(L, 1);
    const float by = 1.0f / (std::sqrt(dot(a, a)) + 0.0001f);
    return computed(L, {a.x * by, a.y * by, a.z * by});
}

// The part an index names: 0 to 2, x, y or z. Null for any other.
float* part(lua_State* L, Vector3& v, int type) {
    if (type == LUA_TNUMBER) {
        const auto at = luaL_checkinteger(L, 2);
        return at == 0 ? &v.x : at == 1 ? &v.y : at == 2 ? &v.z : nullptr;
    }
    const char* name = luaL_checkstring(L, 2);
    if (std::strlen(name) != 1)
        return nullptr;
    return *name == 'x' ? &v.x : *name == 'y' ? &v.y : *name == 'z' ? &v.z : nullptr;
}

// @ 0x002273C4
int index(lua_State* L) {
    auto& v = const_cast<Vector3&>(check_vector(L, 1));
    const int type = lua_type(L, 2);
    if (type != LUA_TNUMBER && type != LUA_TSTRING)
        return 1;   // the index itself
    if (const float* value = part(L, v, type)) {
        lua_pushnumber(L, *value);
        return 1;
    }
    if (type == LUA_TSTRING) {
        constexpr luaL_Reg kFunctions[] = {{"dot", dot}, {"cross", cross}, {"mod", mod}, {"modSqr", mod_squared}, {"norm", norm}};
        const char* name = luaL_checkstring(L, 2);
        for (const luaL_Reg& function : kFunctions)
            if (std::strcmp(name, function.name) == 0) {
                lua_pushcfunction(L, function.func);
                return 1;
            }
    }
    lua_pushnil(L);
    return 1;
}

// @ 0x0022762C
int set_index(lua_State* L) {
    auto& v = const_cast<Vector3&>(check_vector(L, 1));
    const float value = luaL_checknumber(L, 3);
    const int type = lua_type(L, 2);
    if (type != LUA_TNUMBER && type != LUA_TSTRING)
        return 1;
    if (float* place = part(L, v, type))
        *place = value;
    else if (type == LUA_TNUMBER || std::strlen(luaL_checkstring(L, 2)) == 1)   // a longer name is let pass
        return luaL_error(L, "Invalid access to base::math::CVector3D element");
    return 1;
}

// 0x006C829C
constexpr luaL_Reg kMethods[] = {{"__gc", forget},     {"__tostring", to_text}, {"__add", add},     {"__sub", subtract},
                                 {"__mul", multiply},  {"__div", divide},       {"__unm", negate},  {"__eq", equal},
                                 {"__index", index},   {"__newindex", set_index}, {nullptr, nullptr}};

}  // namespace

void* userdata_of(lua_State* L, int index, const char* type) {
    void* data = lua_touserdata(L, index);
    if (!data || !lua_getmetatable(L, index)) {
        // FIX (A): with fewer than two values there, the original's stack ends before its start.
        lua_settop(L, std::max(lua_gettop(L) - 2, 0));
        return nullptr;
    }
    luaL_getmetatable(L, type);
    if (!lua_rawequal(L, -1, -2))
        data = nullptr;
    lua_pop(L, 2);
    return data;
}

void add_vector_type(lua_State* L) {
    luaL_newmetatable(L, kVectorType);
    luaL_register(L, nullptr, kMethods);
    lua_pushcclosure(L, new_vector, 0);
    lua_setfield(L, LUA_GLOBALSINDEX, "V3D");
}

}  // namespace msr::script
