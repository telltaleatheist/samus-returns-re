#include "game/script/delayed_calls.h"

#include <algorithm>
#include <cstring>

#include "game/lua/script_garbage.h"
#include "game/script/native_functions.h"
#include "game/script/report.h"
#include "game/script/script_host.h"

namespace msr::script {

DelayedCalls* g_delayed_calls = nullptr;

std::unique_ptr<Callback> Callback::from(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TFUNCTION) {
        lua_pushvalue(L, index);
        const int reference = luaL_ref(L, LUA_REGISTRYINDEX);
        return std::make_unique<Callback>(L, reference, "__[ANONYMOUS CLOSURE]__");
    }
    if (lua_isstring(L, index))
        return std::make_unique<Callback>(L, LUA_NOREF, luaL_checkstring(L, index));
    return nullptr;
}

Callback::~Callback() {
    if (reference_ != LUA_NOREF)
        luaL_unref(L_, LUA_REGISTRYINDEX, reference_);
}

bool Callback::push() const {
    if (reference_ == LUA_NOREF)
        return find_function(L_, name_.c_str());
    lua_rawgeti(L_, LUA_REGISTRYINDEX, reference_);
    if (lua_type(L_, -1) == LUA_TFUNCTION)
        return true;
    lua_pop(L_, 1);
    return false;
}

int32_t DelayedCalls::add(float delay, bool kept, bool gui, std::unique_ptr<Callback> callback, std::string format, std::vector<Held> values) {
    const int32_t number = next_;
    next_ = static_cast<int32_t>(static_cast<uint32_t>(next_) + 1);
    added_.push_back(std::make_shared<Call>(Call{number, kept, gui, delay, std::move(callback), std::move(format), std::move(values)}));
    return number;
}

template <class Is> void DelayedCalls::remove_if(Is is) {
    for (const auto& call : calls_)
        if (is(*call))
            call->done = true;   // goes at the next update
    std::erase_if(added_, [&](const auto& call) { return is(*call); });
}

void DelayedCalls::remove(std::string_view name) {
    remove_if([&](const Call& call) { return name == call.callback->name(); });
}

void DelayedCalls::remove(int32_t number) {
    remove_if([&](const Call& call) { return call.number == number; });
}

// FIX (A): in the original a call that clears the list is freed while it runs, and then freed again.
void DelayedCalls::clear() {
    for (const auto& call : calls_)
        if (!call->kept)
            call->done = true;
    std::erase_if(calls_, [](const auto& call) { return !call->kept; });
    std::erase_if(added_, [](const auto& call) { return !call->kept; });
}

void DelayedCalls::update(float delta, bool only_gui) {
    for (const auto& call : List(calls_)) {
        if ((only_gui && !call->gui) || call->done)
            continue;
        call->left -= delta;
        if (call->left <= 0) {
            make(*call);
            call->done = true;
        }
    }
    std::erase_if(calls_, [](const auto& call) { return call->done; });
    calls_.insert(calls_.end(), added_.begin(), added_.end());
    added_.clear();
}

void DelayedCalls::make(const Call& call) {
    lua_State* const L = lua::g_state;
    // A letter that isn't one of these four leaves nothing to push, so the original's call fails: it calls whatever lies
    // below the function on Lua's stack.
    if (call.format.size() != call.values.size()) {
        report(Report::kBadArguments, call.callback->name());
        return;
    }
    if (!call.callback->push())
        return;
    for (const Held& value : call.values) {
        if (const auto* number = std::get_if<float>(&value))
            lua_pushnumber(L, *number);
        else if (const auto* whole = std::get_if<int32_t>(&value))
            lua_pushinteger(L, *whole);
        else if (const auto* on = std::get_if<bool>(&value))
            lua_pushboolean(L, *on);
        else
            lua_pushstring(L, std::get<std::string>(value).c_str());
    }
    call_pushed(L, static_cast<int>(call.values.size()), call.callback->name());
}

namespace {

// @ 0x0022BEE4: (delay, function, format, values...)
int32_t add_from_script(lua_State* L, bool kept, bool gui) {
    const float delay = luaL_checknumber(L, 1);
    std::unique_ptr<Callback> callback = Callback::from(L, 2);
    if (!callback)
        return -1;
    const std::string format = luaL_checkstring(L, 3);
    std::vector<DelayedCalls::Held> values;
    int argument = 4;
    for (const char letter : format) {
        switch (letter) {
            case 'b': values.emplace_back(check_boolean(L, argument++)); break;
            case 'f': values.emplace_back(luaL_checknumber(L, argument++)); break;
            case 'i': values.emplace_back(static_cast<int32_t>(luaL_checkinteger(L, argument++))); break;
            case 's': values.emplace_back(std::string(luaL_checkstring(L, argument++))); break;
            default: break;   // takes no argument
        }
    }
    return g_delayed_calls->add(delay, kept, gui, std::move(callback), format, std::move(values));
}

}  // namespace

int add_sf(lua_State* L) { return push_values(L, {add_from_script(L, false, false)}); }
int add_psf(lua_State* L) { return push_values(L, {add_from_script(L, true, false)}); }
int add_guisf(lua_State* L) { return push_values(L, {add_from_script(L, true, true)}); }

int del_sf(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name))
        g_delayed_calls->remove(name);
    return 0;
}

int del_sf_by_id(lua_State* L) {
    int32_t number = 0;
    if (read_arguments(L, "i", &number))
        g_delayed_calls->remove(number);
    return 0;
}

}  // namespace msr::script
