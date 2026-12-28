#include "game/script/script_host.h"

#include <algorithm>
#include <cstring>

#include "game/base/small_letters.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/script/native_functions.h"
#include "game/script/object_types.h"
#include "game/script/report.h"

namespace msr::script {

ScriptHost* g_script_host = nullptr;

void add_game_to_scripts(lua_State* L) {
    add_vector_type(L);
    add_display_object_type(L);
    add_object_type(L);
    for (const NativeTable& table : native_tables())
        add_natives(L, table.name, *table.functions);
}

void load_start_up_scripts(ScriptHost& host) {
    host.load("system/scripts/init.lua", "Init");
    host.load("system/scripts/scenario.lua", "Scenario");
    host.load("system/scripts/camerafxpresets.lua", "CameraFXPresets");
    host.load("system/scripts/cutscenes.lua", "Cutscenes");
    host.load("system/scripts/husks.lua", "Husks");
    host.load("system/scripts/enemies.lua", "Enemies");
    host.load("system/scripts/sound.lua", "Sound");
}

namespace {

// Lua's words for the error on top of the stack. FIX (A): an error that is no text is a null pointer the original reads.
std::string error_text(lua_State* L) {
    const char* text = lua_tostring(L, -1);
    return text ? text : lua_typename(L, lua_type(L, -1));
}

}  // namespace

ScriptHost::Script* ScriptHost::find(const std::string& name) {
    const auto found = std::ranges::find(scripts_, in_small_letters(name), &Script::name);
    return found == scripts_.end() ? nullptr : &*found;
}

ScriptHost::Load ScriptHost::load(const std::string& path, const std::string& name, bool run_main) {
    if (Script* known = find(name)) {
        ++known->loads;
        return Load::kAlready;
    }
    scripts_.push_back({in_small_letters(name), path, 1});
    if (run_file(path, name.c_str(), run_main))
        return Load::kLoaded;
    unload(name);
    return Load::kFailed;
}

ScriptHost::Load ScriptHost::load_by_file_name(const std::string& path, bool run_main) {
    const size_t dot = path.rfind('.');
    if (dot == std::string::npos)
        return Load::kFailed;
    const size_t slash = path.rfind('/');
    const size_t start = slash == std::string::npos ? 0 : slash + 1;
    const std::string name = path.substr(start, start > dot ? std::string::npos : dot - start);
    return name.empty() ? Load::kFailed : load(path, name, run_main);
}

void ScriptHost::forget(const std::string& name) {
    lua_State* const L = lua::g_state;
    lua_pushnil(L);
    lua_setfield(L, LUA_GLOBALSINDEX, name.c_str());
}

void ScriptHost::unload(const std::string& name) {
    Script* const known = find(name);
    if (!known || --known->loads != 0)
        return;
    forget(known->name);
    scripts_.erase(scripts_.begin() + (known - scripts_.data()));
    game::collect_script_garbage();
}

void ScriptHost::unload_all() {
    for (const Script& script : scripts_) {
        forget(script.name);
        game::collect_script_garbage();
    }
    scripts_.clear();
}

void ScriptHost::reload() {
    for (Script& script : scripts_)
        ++script.loads;
}

bool ScriptHost::run_file(const std::string& path, const char* name, bool run_main) {
    // The file is the compiled one beside the name. A name without a dot is none.
    const size_t dot = path.rfind('.');
    if (dot == std::string::npos)
        return false;
    const std::string file = in_small_letters(path.substr(0, dot)) + ".lc";
    std::string data;
    if (!read_(file, &data)) {
        report(Report::kLoadFailed, file);
        return false;
    }
    lua_State* const L = lua::g_state;
    if (name) {
        lua_getfield(L, LUA_GLOBALSINDEX, name);
        const bool there = lua_type(L, -1) != LUA_TNIL;
        lua_remove(L, -1);
        if (!there) {
            lua_createtable(L, 0, 0);
            lua_setfield(L, LUA_GLOBALSINDEX, name);
        }
    }
    // What the chunk returns stays on the stack, as in the original (0x0015C0A4).
    if (luaL_loadbuffer(L, data.data(), data.size(), file.c_str()) != 0 || lua_pcall(L, 0, LUA_MULTRET, 0) != 0) {
        if (lua_type(L, -1) != LUA_TNIL) {
            report(Report::kLoadFailed, file, error_text(L));
            lua_pop(L, 1);
        }
        return false;
    }
    if (name && run_main) {
        lua_getfield(L, LUA_GLOBALSINDEX, name);
        lua_pushstring(L, "main");
        lua_gettable(L, -2);
        lua_remove(L, -2);
        if (lua_type(L, -1) != LUA_TFUNCTION)
            lua_pop(L, 1);
        else if (lua_pcall(L, 0, 0, 0) != 0) {
            report(Report::kCallFailed, std::string(name) + ".main", error_text(L));
            lua_pop(L, 1);
        }
    }
    return true;
}

bool run_text(const char* text) {
    lua_State* const L = lua::g_state;
    if (luaL_loadstring(L, text) == 0 && lua_pcall(L, 0, LUA_MULTRET, 0) == 0) return true;   // what it returns stays on the stack, as in the original
    if (lua_type(L, -1) != LUA_TNIL) {
        report(Report::kCallFailed, text, error_text(L));
        lua_pop(L, 1);
    }
    return false;
}

// FIX (A): the original has room for 255 characters on each side of the dot and doesn't check.
bool find_function(lua_State* L, const char* name) {
    const char* const dot = std::strchr(name, '.');
    if (!dot)
        return false;
    lua_getfield(L, LUA_GLOBALSINDEX, std::string(name, dot).c_str());
    if (lua_type(L, -1) == LUA_TNIL) {
        lua_remove(L, -1);
        return false;
    }
    lua_pushstring(L, dot + 1);
    lua_gettable(L, -2);
    lua_remove(L, -2);
    if (lua_type(L, -1) == LUA_TFUNCTION)
        return true;
    lua_pop(L, 1);
    return false;
}

Answer call_pushed(lua_State* L, int arguments, const char* name) {
    Answer answer;
    answer.worked = lua_pcall(L, arguments, 1, 0) == 0;
    if (answer.worked) {
        answer.given = lua_type(L, -1) != LUA_TNIL;
        answer.number = crt::to_s32(lua_tonumber(L, -1));
    } else {
        report(Report::kCallFailed, name, error_text(L));
    }
    lua_pop(L, 1);
    return answer;
}

CTypedObject* call_for_widget(lua_State* L, int arguments, const char* name) {
    CTypedObject* widget = nullptr;
    if (lua_pcall(L, arguments, 1, 0) != 0)
        report(Report::kCallFailed, name, error_text(L));
    else if (lua_type(L, -1) == LUA_TUSERDATA)
        widget = static_cast<const ObjectRef*>(luaL_checkudata(L, -1, kDisplayObjectType))->get();
    lua_pop(L, 1);
    return widget;
}

bool call(const char* name, std::initializer_list<ScriptValue> values) {
    lua_State* const L = lua::g_state;
    if (!name || !find_function(L, name))
        return false;
    return call_pushed(L, push_values(L, values), name).worked;
}

std::vector<StringId> names_from(const char* name, std::initializer_list<ScriptValue> values) {
    std::vector<StringId> names;
    lua_State* const L = lua::g_state;
    if (!name || !find_function(L, name)) return names;
    if (lua_pcall(L, push_values(L, values), 1, 0) != 0) {
        report(Report::kCallFailed, name, error_text(L));
    } else if (lua_type(L, -1) == LUA_TTABLE) {
        for (lua_pushnil(L); lua_next(L, -2) != 0; lua_pop(L, 1))
            if (lua_type(L, -2) == LUA_TSTRING) names.emplace_back(lua_tostring(L, -2));
    }
    lua_pop(L, 1);
    return names;
}

Properties properties_from(const char* name) {
    Properties told;
    lua_State* const L = lua::g_state;
    if (!name || !find_function(L, name)) return told;
    if (lua_pcall(L, 0, 1, 0) != 0) report(Report::kCallFailed, name, error_text(L));
    else read_properties(L, &told, -1);
    lua_pop(L, 1);
    return told;
}

int does_nothing(lua_State*) { return 0; }
int answers_no(lua_State* L) { return push_values(L, {false}); }
int answers_yes(lua_State* L) { return push_values(L, {true}); }

int do_file(lua_State* L) {
    const char* path = nullptr;
    if (read_arguments(L, "s", &path))
        g_script_host->run_file(path, nullptr, true);
    return 0;
}

int import_library(lua_State* L) {
    const char* path = nullptr;
    bool run_main = true;
    if (read_arguments(L, "s|b", &path, &run_main))
        g_script_host->load_by_file_name(path, run_main);
    return 0;
}

int import_library_with_name(lua_State* L) {
    const char *path = nullptr, *name = nullptr;
    bool run_main = true;
    if (read_arguments(L, "ss|b", &path, &name, &run_main))
        g_script_host->load(path, name, run_main);
    return 0;
}

int release_library(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name))
        g_script_host->unload(name);
    return 0;
}

int release_all_libraries(lua_State*) {
    g_script_host->unload_all();
    return 0;
}

int reload_scripts(lua_State* L) {
    g_script_host->reload();
    return push_values(L, {false});
}

int log_message(lua_State* L) {
    int32_t level = 0;
    const char* text = nullptr;
    read_arguments(L, "is", &level, &text);
    return 0;
}

}  // namespace msr::script
