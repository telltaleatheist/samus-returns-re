// Values between scripts and the game: reading a native function's arguments by a format, and giving values to a script.
// docs/lua.md, "Native functions".
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"

struct lua_State;   // game/lua/lua_api.h has the rest

namespace msr {
class CTypedObject;
class NamedValues;
}

namespace msr::script {

// A table of named values, in the order they were added.
struct Properties {
    using Held = std::variant<float, int32_t, bool, std::string, Vector3>;
    std::vector<std::pair<StringId, Held>> values;
    void set(const StringId& name, Held value);
    // The value of that name if it has that type, else the other one.
    template <class T> T get(const StringId& name, T without) const {
        for (const auto& [known, held] : values)
            if (const T* const kept = known == name ? std::get_if<T>(&held) : nullptr) return *kept;
        return without;
    }
    // The same for a number, whole or not.
    float number(const StringId& name, float without) const {
        for (const auto& [known, held] : values)
            if (known == name && std::holds_alternative<int32_t>(held)) return static_cast<float>(std::get<int32_t>(held));
        return get(name, without);
    }
};

// The game's own check for a boolean: any true value will do, and false. @ 0x0020D8E4
bool check_boolean(lua_State* L, int argument);
// A vector, or an error. @ 0x00222B84
const Vector3& check_vector(lua_State* L, int argument);
// The object, null when it is gone or the argument is no userdata; an error for another userdata. @ 0x0017F458
CTypedObject* check_object(lua_State* L, int argument);
// Adds a table's named numbers, texts and booleans; other values are left out. A number is whole unless it is written with a
// point or its name starts with an f. @ 0x001FFAC8
void read_properties(lua_State* L, Properties* out, int argument);
// Sets a widget's or a sheet's values to those, all but vectors. In gui_functions.cpp, inline at each reader in the original.
void fill(NamedValues& to, const Properties& from);
// Sets the object's fields of those names. A name it doesn't have, or a value of another type than the field's, is passed
// over. @ 0x002760B8
void set_fields(CTypedObject& object, const Properties& properties);

namespace arguments {

template <class T> constexpr char letter = 0;
template <> inline constexpr char letter<float> = 'f';
template <> inline constexpr char letter<double> = 'd';
template <> inline constexpr char letter<int32_t> = 'i';
template <> inline constexpr char letter<bool> = 'b';
template <> inline constexpr char letter<const char*> = 's';
template <> inline constexpr char letter<Vector3> = 'v';
template <> inline constexpr char letter<CTypedObject*> = 'o';
template <> inline constexpr char letter<Properties> = 't';
template <> inline constexpr char letter<std::vector<std::string>> = 'S';
template <> inline constexpr char letter<std::vector<bool>> = 'B';
template <> inline constexpr char letter<std::vector<float>> = 'F';
template <> inline constexpr char letter<std::vector<int32_t>> = 'I';

// A format that is checked against the variables when the program is built.
template <class... T> struct Format {
    const char* text;
    consteval Format(const char* format) : text(format) {
        const char wanted[] = {letter<T>..., '\0'};
        size_t at = 0;
        for (const char* c = format; *c; ++c)
            if (*c != '|' && *c != '_' && wanted[at++] != *c)
                throw "the format's letter isn't the variable's type";
        if (at != sizeof...(T))
            throw "the format has too few letters";
    }
};

bool read(lua_State* L, int first, bool more_allowed, const char* format, void* const* out);

}  // namespace arguments

// Reads the arguments after the first `skipped` ones. Letters: f d i b s v o t, S B F I for a table as a list, _ skips one,
// and those after | may be missing; their variables are then left alone. A wrong type is a Lua error. False when there are
// more arguments than letters, unless `more_allowed`; the variables are set then too. @ 0x002253A4
template <class... T>
bool read_arguments_from(lua_State* L, int skipped, bool more_allowed, std::type_identity_t<arguments::Format<T...>> format, T*... out) {
    void* const places[] = {out..., nullptr};
    return arguments::read(L, skipped, more_allowed, format.text, places);
}
// The same from the first one. @ 0x002251B8
template <class... T> bool read_arguments(lua_State* L, std::type_identity_t<arguments::Format<T...>> format, T*... out) {
    return read_arguments_from<T...>(L, 0, false, format, out...);
}

// A value given to a script. A null text is nil.
using ScriptValue = std::variant<float, int32_t, bool, const char*, Vector3, const Properties*>;

// Values a script gave to be handed to a function later: one for each of a format's letters f i b s. Any other letter takes
// nothing, so the values are then fewer than the letters.
using HeldValue = std::variant<float, int32_t, bool, std::string>;
std::vector<HeldValue> read_held(lua_State* L, int argument, const char* format);
void push_held(lua_State* L, const std::vector<HeldValue>& values);

// Pushes them in order and answers how many. @ 0x001F09C0
int push_values(lua_State* L, std::initializer_list<ScriptValue> values);
void push_vector(lua_State* L, const Vector3& value);         // @ 0x0017E92C, which leaves the numbers to its caller
void push_object(lua_State* L, CTypedObject& object);         // @ 0x0020D9EC
void push_widget(lua_State* L, CTypedObject& widget);          // the same of the menus' own type. @ 0x0022EA44
void push_properties(lua_State* L, const Properties& values);   // @ 0x0017E994

}  // namespace msr::script
