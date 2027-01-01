// The native functions that hand what a script gives to another part of the game.
#include <string_view>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/sound/music_keeper.h"
#include "game/text/texts.h"
#include "game/world/blocks.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/component.h"
#include "game/world/cutscene.h"
#include "game/world/drop_component.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/husks.h"
#include "game/world/input_component.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"

namespace msr::script {

int add_camera_fx_preset(lua_State* L) {
    const char* name = nullptr;
    const char* class_name = nullptr;
    Properties fields;
    if (read_arguments(L, "sst", &name, &class_name, &fields))
        game::add_camera_preset(name, class_name, fields);
    return 0;
}

int play_camera_fx_preset(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name)) game::shake_camera(StringId(name), {0, 0, 0});
    return 0;
}

int play_directional_camera_fx_preset(lua_State* L) {
    const char* name = nullptr;
    Vector3 direction{0, 0, 0};
    if (read_arguments(L, "sv", &name, &direction)) game::shake_camera(StringId(name), direction);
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

// Around the thing of that name; without one nothing is played.
int play_relative_camera_animation(lua_State* L) {
    static const StringId kFile("AnimationPath");
    game::CCameraComponent* const camera = game::game_camera(game::game_entities());
    const char* name = nullptr;
    Properties options;
    if (!camera || !read_arguments(L, "st", &name, &options)) return 0;
    if (game::CEntity* const around = game::game_entities().find(StringId(name), game::EntityLists::kAsScripts))
        camera->play_file(options, StringId(options.get(kFile, std::string()).c_str()), around);
    return 0;
}

static int play_music_stream(lua_State* L, void (*when_over)(const char*)) {
    int32_t place = 0, loop_from = 0, loop_to = 0, change = 0;   // the original keeps the loop, and nothing looks at it
    sound::Piece piece;
    const char* path = nullptr;
    if (!read_arguments(L, "isiiiffi", &place, &path, &loop_from, &loop_to, &piece.repeats, &piece.fade_out, &piece.fade_in, &change) || !path || !*path) return 0;
    piece.change = uint32_t(change);
    piece.when_over = when_over;
    game::play_music_stream(path, size_t(place), piece, 0);
    return 0;
}

int play_music_stream(lua_State* L) { return play_music_stream(L, nullptr); }

// Whoever plays can be steered again as it is over. 0x0023DEF0
int play_music_stream_on_save_station(lua_State* L) {
    return play_music_stream(L, [](const char*) {
        game::CEntity* const player = game::game_entities().m_player.get();
        if (auto* const input = player ? dynamic_cast<game::CInputComponent*>(player->way(game::Way::kInput)) : nullptr) input->ignore_all(false, false);
    });
}

int set_current_environment_preset(lua_State* L) {
    const char* look = nullptr;
    bool again = false;
    if (read_arguments(L, "s|b", &look, &again)) game::choose_look(StringId(look), again, false);
    return 0;
}

// FIX (A): the original makes the sub-areas when a script asks before there are any, here and in the next. docs/fixes.md
int set_collision_camera_locked(lua_State* L) {
    const char* shape = nullptr;
    bool held = false;
    if (!read_arguments(L, "sb", &shape, &held) || !game::g_sub_areas) return 0;
    held ? game::g_sub_areas->hold_camera(StringId(shape)) : game::g_sub_areas->let_camera_go();
    return 0;
}

int set_collision_camera_transition_override(lua_State* L) {
    const char *from = nullptr, *to = nullptr;
    float interp = 0, seconds = 0;
    if (read_arguments(L, "ssff", &from, &to, &interp, &seconds) && game::g_sub_areas)
        game::g_sub_areas->set_camera_change({StringId(from), StringId(to), seconds, interp});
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

// "checkpoint", or "savedata" for the player's file, too.
int save_game(lua_State* L) {
    const char *where = nullptr, *key = nullptr, *start_point = nullptr;
    bool same_too = false;
    if (!read_arguments(L, "sssb", &where, &key, &start_point, &same_too)) return 0;
    if (std::string_view(where) == "checkpoint") game::g_game->keep(String(key), String(start_point), {.same_too = same_too});
    else if (std::string_view(where) == "savedata") game::g_game->save(String(key), String(start_point), same_too, {});
    return 0;
}

int save_new_game(lua_State*) {
    game::g_game->keep_new_game();
    return 0;
}

int load_scenario(lua_State* L) {
    const char *level = nullptr, *scenario = nullptr, *start_point = nullptr, *player = nullptr;
    int32_t fade_in = 1;
    if (!read_arguments(L, "ssssi", &level, &scenario, &start_point, &player, &fade_in)) return 0;
    game::GameObject& game = *game::g_game;
    if (!game.m_mode || !(game.m_mode->m_name == "INGAME")) game.ask_for_mode(String("INGAME"));
    game.ask_for_scenario(String(level), String(scenario), String(start_point), StringId(player), uint8_t(fade_in), String(""), String(""));
    return 0;
}

int previous_load_was_reload(lua_State* L) {
    lua_pushboolean(L, game::g_game->m1800);
    return 1;
}

int previous_game_mode(lua_State* L) {
    lua_pushstring(L, game::g_game->m_previous_mode.c_str());
    return 1;
}

int reset_total_play_time(lua_State*) {
    game::g_game->m_time_played = 0;
    return 0;
}

// A truth value, and false for one that isn't there.
int get_from_game_blackboard_section(lua_State* L) {
    const char *section = nullptr, *name = nullptr;
    if (!read_arguments(L, "ss", &section, &name)) return 0;
    bool value = false;
    game::g_game->m_board.get(StringId(section).hash(), StringId(name), &value);
    return push_values(L, {value});
}

// Left out: the sound that waits for this ends (0x0037FEE8).
int launch_cutscene(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name)) game::g_cutscenes.launch(String(name));
    return 0;
}

int change_cutscene(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name)) game::g_cutscenes.change(String(name));
    return 0;
}

game::CEntity* entity_named(lua_State* L) {
    const char* name = nullptr;
    return read_arguments(L, "s", &name) ? game::game_entities().find(StringId(name), game::EntityLists::kAsScripts) : nullptr;
}

int add_entity_to_update_in_cutscene(lua_State* L) {
    if (game::CEntity* const its = entity_named(L)) game::g_cutscenes.step_too(*its);
    return 0;
}

int remove_entity_to_update_in_cutscene(lua_State* L) {
    if (const game::CEntity* const its = entity_named(L)) game::g_cutscenes.step_no_more(*its);
    return 0;
}

int is_cutscene_playing(lua_State* L) { return push_values(L, {game::cutscene_is_playing()}); }

int set_player_input_enabled(lua_State* L) {
    bool on = false, stops = false;
    if (!read_arguments(L, "bb", &on, &stops)) return 0;
    const game::CEntity* const player = game::game_entities().m_player.get();
    if (auto* const its = player ? static_cast<game::CInputComponent*>(player->way(game::Way::kInput)) : nullptr) its->ignore_all(!on, stops);
    return 0;
}

int set_default_blackboard_package(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name))
        game::g_game->m_saved_board.set_default_package(StringId(name));
    return 0;
}

// By their numbers. The last has no name of its own: any other text sets it.
constexpr const char* kUncovers[] = {"AnyWeapon", "AnyWeaponButBeams", ""};

int reveal_tiles_mode(lua_State* L) { return push_values(L, {kUncovers[uint32_t(game::g_block_rules.m_uncovers)]}); }

int set_reveal_tiles_mode(lua_State* L) {
    const char* mode = nullptr;
    if (!read_arguments(L, "s", &mode)) return 0;
    const std::string_view name(mode);
    game::g_block_rules.m_uncovers = name == kUncovers[0] ? game::Uncovers::kAnyWeapon : name == kUncovers[1] ? game::Uncovers::kAnyWeaponButBeams : game::Uncovers::kNone;
    return 0;
}

int block_hits_are_locked(lua_State* L) { return push_values(L, {game::g_block_rules.m_hits_are_locked}); }

int set_block_hits_locked(lua_State* L) {
    bool locked = false;
    if (read_arguments(L, "b", &locked)) game::g_block_rules.m_hits_are_locked = locked;
    return 0;
}

int enable_drops_attraction(lua_State* L) {
    bool on = false;
    if (read_arguments(L, "b", &on)) game::flying_drops().m_attracts = on;
    return 0;
}

int drops_are_attracted(lua_State* L) { return push_values(L, {game::flying_drops().m_attracts}); }

int drops_attraction_radius(lua_State* L) { return push_values(L, {crt::to_s32(game::flying_drops().m_attraction_radius)}); }

int set_boss_checkpoints(lua_State* L) {
    const char *before = nullptr, *after = nullptr, *groups[3] = {};
    if (read_arguments(L, "sssss", &before, &after, &groups[0], &groups[1], &groups[2])) game::boss_checkpoints().near(before, after, groups[0], groups[1], groups[2]);
    return 0;
}

int open_boss_doors(lua_State*) {
    game::boss_checkpoints().open_doors();
    return 0;
}

int set_drops_attraction_radius(lua_State* L) {
    int32_t radius = 0;
    if (read_arguments(L, "i", &radius)) game::flying_drops().m_attraction_radius = static_cast<float>(radius);
    return 0;
}

int drops_attraction_acceleration(lua_State* L) { return push_values(L, {crt::to_s32(game::flying_drops().m_attraction_acceleration)}); }

int set_drops_attraction_acceleration(lua_State* L) {
    int32_t faster = 0;
    if (read_arguments(L, "i", &faster)) game::flying_drops().m_attraction_acceleration = static_cast<float>(faster);
    return 0;
}

int set_first_statue_played(lua_State* L) {
    bool played = false;
    if (read_arguments(L, "b", &played)) game::drop_limits().m_first_statue_played = played;   // 0x002B5F54
    return 0;
}

// What it is given says whether they are heard.
int take_all_drops(lua_State* L) {
    bool heard = false;
    if (read_arguments(L, "b", &heard)) game::flying_drops().take_all(heard);
    return 0;
}

}  // namespace msr::script
