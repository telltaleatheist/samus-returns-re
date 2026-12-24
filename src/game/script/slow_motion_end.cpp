#include "game/script/slow_motion_end.h"

#include <cstring>

#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/script/native_functions.h"
#include "game/script/report.h"
#include "game/script/script_host.h"

namespace msr::script {

void call_slow_motion_end(const String& function, const String& kinds, const SlowMotionValues* values) {
    if (!values || !*kinds.c_str()) {
        call(function.c_str());
        return;
    }
    // A letter that isn't f i b s makes the call fail, as in DelayedCalls::make.
    if (std::strlen(kinds.c_str()) != values->values.size()) {
        report(Report::kBadArguments, function.c_str());
        return;
    }
    lua_State* const L = lua::g_state;
    if (!find_function(L, function.c_str()))
        return;
    push_held(L, values->values);
    call_pushed(L, static_cast<int>(values->values.size()), function.c_str());
}

int call_at_slow_motion_end(lua_State* L) {
    const char* function = nullptr;
    if (read_arguments(L, "s", &function))
        game::g_game->call_at_slow_motion_end(function, "", nullptr);
    return 0;
}

// FIX (A): the original writes a text of more than 255 characters past its buffer when the call is due; ours loses its end.
int call_at_slow_motion_end_with(lua_State* L) {
    const char* const function = luaL_checkstring(L, 1);
    const char* const kinds = luaL_checkstring(L, 2);
    std::vector<HeldValue> values = read_held(L, 3, kinds);
    for (HeldValue& value : values)
        if (auto* text = std::get_if<std::string>(&value); text && text->size() > 255)
            text->resize(255);
    game::g_game->call_at_slow_motion_end(function, kinds, new SlowMotionValues{std::move(values)});
    return 0;
}

}  // namespace msr::script
