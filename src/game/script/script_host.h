// Loading the game's scripts and calling them. docs/lua.md, "Loading scripts" and "Calling scripts".
#pragma once
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "game/script/arguments.h"

struct lua_State;   // game/lua/lua_api.h has the rest

namespace msr::script {

// The scripts that are loaded, each a file that fills a global table of its own. The one at 0x0076F280, made by 0x00135208.
class ScriptHost {
 public:
    // Reads one of the game's files whole.
    using ReadFile = std::function<bool(const std::string& path, std::string* data)>;
    enum class Load { kFailed, kAlready, kLoaded };   // the original has a fourth, for a script read again, but never gives it

    explicit ScriptHost(ReadFile read) : read_(std::move(read)) {}
    bool read(const std::string& path, std::string* data) const { return read_(path, data); }

    // Loads a script as `name`, and with `run_main` calls its main. The list has names in small letters; the script's table
    // has the name as it was given. One that is loaded already is only counted, and each
    // load needs its own unload. @ 0x00134F7C
    Load load(const std::string& path, const std::string& name, bool run_main = true);
    // The same, named after its file. @ 0x00336078
    Load load_by_file_name(const std::string& path, bool run_main);
    // Unloading takes the global table of the name in small letters away, so a script with a capital in its name keeps its
    // table, and loading it again adds to that. @ 0x0014AD28
    void unload(const std::string& name);
    void unload_all();                      // @ 0x00120608, 0x00335F8C
    void reload();                          // means to read every script again, but only counts each once more. @ 0x003361EC
    // Runs a file's code, its path in small letters, with a table for it when it has a name. @ 0x0012DF30, 0x001423B0
    bool run_file(const std::string& path, const char* name, bool run_main);

    struct Script {
        std::string name;
        std::string path;
        int32_t loads;
    };
    const std::vector<Script>& scripts() const { return scripts_; }   // in the order they were loaded

 private:
    Script* find(const std::string& name);
    void forget(const std::string& name);
    ReadFile read_;
    std::vector<Script> scripts_;
};
extern ScriptHost* g_script_host;   // @ 0x0076F280

// Adds the game's types and functions to a new Lua state. The part of 0x0010C450 after its libraries.
void add_game_to_scripts(lua_State* L);
// The seven scripts the game starts with, from 0x0010D6B8.
void load_start_up_scripts(ScriptHost& host);

bool run_text(const char* text);        // lines of a script. False when they don't run. @ 0x00220300, 0x00223064

// Pushes the function a name like Scenario.OnEvent stands for, split at its first dot. False, with nothing pushed, when
// there is none. @ 0x001DE238
bool find_function(lua_State* L, const char* name);

// What a script's function answered.
struct Answer {
    bool worked = false;   // no error. The other two are then as the function's first result was
    bool given = false;    // anything but nil
    int32_t number = 0;
};
// Calls the function under `arguments` values on the stack. `name` is for our log. @ 0x001C3BAC
Answer call_pushed(lua_State* L, int arguments, const char* name);

// The same for a function that makes a widget: that one, or null when it gave no object. An object of the other type is a Lua
// error, outside any call of ours. @ 0x0023F940
CTypedObject* call_for_widget(lua_State* L, int arguments, const char* name);

// Calls a script's function by name. False when there is none or it stopped with an error. @ 0x0018406C
bool call(const char* name, std::initializer_list<ScriptValue> values = {});

// The names in the table that a script's function answers with, in the table's order; none without a function or a table. In 0x001E1E04, 0x001FFA38
std::vector<StringId> names_from(const char* name, std::initializer_list<ScriptValue> values = {});
// All of it. @ 0x001FFA38 as 0x0021AC94 asks it
Properties properties_from(const char* name);

// Makes the calls scripts have put off that are due (delayed_calls.h). `only_gui`: while the game is paused.
void make_delayed_calls(float delta, bool only_gui);

}  // namespace msr::script
