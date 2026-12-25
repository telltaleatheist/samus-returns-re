// Screens made by their scripts. docs/menus.md, "How a screen is made".
#include <string>

#include "game/lua/script_garbage.h"
#include "game/menus/display_object.h"
#include "game/menus/menu_manager.h"
#include "game/script/script_host.h"

namespace msr::game {

namespace {

// Calls the script's Create. @ 0x0044C0A8
CDisplayObject* create(const String& name, const String& composition, const script::Properties* properties) {
    lua_State* const L = lua::g_state;
    const std::string function = std::string(composition.c_str()) + ".Create";
    if (!script::find_function(L, function.c_str())) return nullptr;
    const int given = properties ? script::push_values(L, {name.c_str(), properties}) : script::push_values(L, {name.c_str()});
    return static_cast<CDisplayObject*>(script::call_for_widget(L, given, function.c_str()));
}

}  // namespace

CDisplayObject* make_composition(const String& name, const String& composition, const script::Properties* properties) {
    const std::string file = std::string("gui/scripts/") + composition.c_str() + ".lua";
    if (script::g_script_host->load(file, composition.c_str(), false) == script::ScriptHost::Load::kFailed) return nullptr;
    return create(name, composition, properties);
}

}  // namespace msr::game
