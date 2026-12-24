// Calls that scripts put off: AddSF and its relatives. docs/lua.md, "Work across frames".
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "game/lua/lua_api.h"
#include "game/script/arguments.h"

namespace msr::script {

// What a delayed call calls: a function kept in Lua's registry (vtable 0x006CBDD8), or the name of one, looked up when it
// is due (vtable 0x006D073C).
class Callback {
 public:
    // From a value on the stack. Null when it is neither a function nor a text. @ 0x0022A574
    static std::unique_ptr<Callback> from(lua_State* L, int index);
    Callback(lua_State* L, int reference, std::string name) : L_(L), reference_(reference), name_(std::move(name)) {}
    ~Callback();                                       // 0x00252028, 0x0031698C
    Callback(const Callback&) = delete;
    Callback& operator=(const Callback&) = delete;
    bool push() const;                                 // the function, or nothing and false. 0x00251FC4, 0x00316950
    const char* name() const { return name_.c_str(); }   // 0x0059FED8, 0x005AEB64

 private:
    lua_State* L_;
    int reference_;   // LUA_NOREF for a name
    std::string name_;
};

// The one at 0x0076F2B4, made by 0x001378FC.
class DelayedCalls {
 public:
    using Held = std::variant<float, int32_t, bool, std::string>;

    // Answers the call's number. Delays are in seconds of game time. A call `kept` stays when the list is cleared; a `gui`
    // one also counts down while the rest of the game stands still. @ 0x003E0AF4
    int32_t add(float delay, bool kept, bool gui, std::unique_ptr<Callback> callback, std::string format, std::vector<Held> values);
    void remove(std::string_view name);   // @ 0x003E0D4C
    void remove(int32_t number);          // @ 0x003E0E4C
    void clear();                         // all but the kept ones. @ 0x0014E320
    // Counts down and makes the calls that are due, in the order they were added. One added meanwhile waits for the next
    // update. @ 0x003E0F28
    void update(float delta, bool only_gui);

 private:
    struct Call {   // 0x28 bytes. @ 0x0034DD9C
        int32_t number;                       // +0x00
        bool kept;                            // +0x04
        bool gui;                             // +0x05
        float left;                           // +0x08
        std::unique_ptr<Callback> callback;   // +0x0C
        std::string format;                   // +0x10
        std::vector<Held> values;             // +0x24
        bool done = false;                    // the original has a third list for these, at +0x30
    };
    using List = std::vector<std::shared_ptr<Call>>;
    template <class Is> void remove_if(Is is);
    static void make(const Call& call);       // @ 0x0034DA44

    List calls_;             // +0x00
    List added_;             // +0x18: since the last update
    int32_t next_ = 0;       // +0x48
};
extern DelayedCalls* g_delayed_calls;   // @ 0x0076F2B4

}  // namespace msr::script
