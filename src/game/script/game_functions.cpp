// The native functions that hand what a script gives to another part of the game.
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/text/texts.h"
#include "game/world/husks.h"

namespace msr::script {

int add_camera_fx_preset(lua_State* L) {
    const char* name = nullptr;
    const char* class_name = nullptr;
    Properties fields;
    if (read_arguments(L, "sst", &name, &class_name, &fields))
        game::add_camera_preset(name, class_name, fields);
    return 0;
}

int play_camera_animation(lua_State* L) {
    static const StringId kFile("AnimationPath");
    game::CCameraComponent* const camera = game::game_camera(game::game_entities());
    Properties options;
    if (camera && read_arguments(L, "t", &options))
        camera->play_file(options, StringId(options.get(kFile, std::string()).c_str()));
    return 0;
}

int add_husk(lua_State* L) {
    Properties fields;
    if (read_arguments(L, "t", &fields))
        game::add_husk(fields);
    return 0;
}

int set_default_path(lua_State* L) {
    const char* path = nullptr;
    if (read_arguments(L, "s", &path))
        game::g_game->m_data_path = String(path);
    return 0;
}

int set_scenario_blackboard_section(lua_State* L) {
    const char* scenario = nullptr;
    const char* section = nullptr;
    if (read_arguments(L, "ss", &scenario, &section))
        game::g_game->add_blackboard_section(StringId(scenario), StringId(section));
    return 0;
}

int get_language(lua_State* L) {
    lua_pushstring(L, text::g_texts ? text::language_name(text::g_texts->language()) : "");
    return 1;
}

// FIX (A): what is no text in the list, the original measures at null.
int add_blackboard_package(lua_State* L) {
    const char* name = nullptr;
    std::vector<std::string> sections;
    if (read_arguments(L, "sS", &name, &sections)) {
        std::vector<uint32_t> ids;
        for (const std::string& section : sections)
            ids.push_back(name_hash(section));
        game::g_game->m_saved_board.add_package(StringId(name), ids);
    }
    return 0;
}

int set_default_blackboard_package(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name))
        game::g_game->m_saved_board.set_default_package(StringId(name));
    return 0;
}

}  // namespace msr::script
