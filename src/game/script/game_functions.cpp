// The native functions that hand what a script gives to another part of the game.
#include "game/camera/camera_presets.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"

namespace msr::script {

int add_camera_fx_preset(lua_State* L) {
    const char* name = nullptr;
    const char* class_name = nullptr;
    Properties fields;
    if (read_arguments(L, "sst", &name, &class_name, &fields))
        game::add_camera_preset(name, class_name, fields);
    return 0;
}

}  // namespace msr::script
