#include "game/world/level_loading.h"

#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/world/level_loading_steps.h"

namespace msr::game {
namespace {

String level_file(const GameObject& game, const char* ending) {
    const std::string scenario = game.m_request.m_scenario.c_str();
    return String((std::string(game.m_data_path.c_str()) + "maps/levels/" + game.m_request.m_level.c_str() + "/" + scenario + "/" + scenario + ending).c_str());
}

bool load_scripts(const GameObject& game) {
    const String& scenario = game.m_request.m_scenario;
    const bool loaded = load_level_script(level_file(game, ".lua"), scenario);
    load_level_script(level_file(game, "_auto.lua"), String((std::string(scenario.c_str()) + "_auto").c_str()));   // whether it is there or not
    collect_script_garbage();
    const bool ready = loaded && script::call("Scenario.SetCurrentScenario", {scenario.c_str()});
    collect_script_garbage();
    return ready;
}

void enter_first_sub_area(const GameObject& game) {
    const String& start = game.m_request.m_start_point;
    if (*start.c_str() && a_player_is_there() && start_point_is_there(start))
        put_player_at(start);
    else if (has_one_sub_area())
        enter_only_sub_area();
}

void keep_where_player_is(GameObject& game) {
    const uint32_t player = StringId("PLAYER").hash();
    game.m_board.set(player, StringId("LevelID"), game.m_request.m_level);
    game.m_board.set(player, StringId("ScenarioID"), game.m_request.m_scenario);
    game.m_board.set(player, StringId("StartPoint"), game.m_request.m_start_point);
}

void tell_scripts_of_level(const GameObject& game) {
    const ScenarioRequest& asked = game.m_request;
    if (asked.m71) {
        script::call("ScenarioMenu.InitScenarioMenuGameBlackboard", {asked.m_scenario.c_str()});
        reset_player();
    }
    script::call("Scenario.InitScenario", {asked.m_level.c_str(), asked.m_scenario.c_str(), asked.m_start_point.c_str(), asked.m59});
}

void fade_in(GameObject& game) {
    if (game.m_request.m_fade_in == 1) {
        float delay = game.m784;
        if (game.m_fade_in_seconds > 0.0f) {
            delay = game.m_fade_in_seconds;
            game.m_fade_in_seconds = -1.0f;
        }
        game.m_transition_fades = true;
        const float black[3] = {0, 0, 0};
        if (!game.m_first_fade.m_rectangle->m_is_fading || game.m_first_fade.m_is_out) game.m_first_fade.fade_in(delay, 1.0f, 0.25f, black);
    } else if (game.m_request.m_fade_in == 2) {
        game.m_menu_fade.fade_in(1.0f);
    }
}

void show_camera_asked_for(const GameObject& game) {
    const String& camera = game.m_request.m_camera;
    if (!*camera.c_str() || !camera_is_there()) return;
    if (std::string_view(camera.c_str()).find('.') != std::string_view::npos)
        script::call(camera.c_str());
    else
        show_level_camera(camera);
}

}  // namespace

void load_scenario(const ScenarioRequest& request) {
    GameObject& game = *g_game;
    if (&request != &game.m_request) game.m_request = request;
    game.m_scenario_is_loading = true;
    game.m1800 = game.m_request.m59;
    // With the data path twice, as the original has it (0x00116544, 0x001169FC): no set is found once a script has given one.
    const StringId packs((std::string(game.m_data_path.c_str()) + level_file(game, ".bmssd").c_str()).c_str());
    // The original looks up the text #SCENARIO_ and the scenario's name in capitals here, and does nothing with it.
    take_player_out_of_scenario();
    show_loading_screen(!(game.m_request.m_level == "c50_gui"));
    stop_level_sounds();
    if (cutscenes_let_music_end() && !level_is_there() && !(game.m_request.m_scenario == "s130_throne_room") && !(game.m_request.m_scenario == "s220_mirror_of_fate"))
        end_music(1.0f);
    reset_12F4EC();
    if (level_is_there()) leave_scenario();
    if (game.m_mode) game.m_mode->v44();
    if (!game.m_request.m_player_name.empty() && !first_player_is_there()) {
        make_player();
        collect_script_garbage();
    }
    game.m31C = packs;
    mount_level_packs(packs);
    let_camera_go();
    drop_delayed_calls();
    tell_sounds_of_loading(true);
    read_scenario_files(game);
    game.m139C = true;
    begin_drawing_anew();
    game.m_level = StringId(game.m_request.m_level.c_str());
    game.m_scenario = StringId(game.m_request.m_scenario.c_str());
    settle_15CF18();
    // After RECOVERY the original also tidies its memory (its allocator's +0x38 and +0x30).
    tell_sounds_of_loading(false);
    game.m_scenario_is_loading = false;
    start_scenario(game);
}

void forget_level_before(GameObject& game, const String& scenario) {
    if (game.m_request.m5A) game.m_volatile_board.clear();
    if (game.m_request.m59) return;
    unload_level_script(String((std::string(scenario.c_str()) + "_auto").c_str()));
    unload_level_script(scenario);
}

void read_scenario_files(GameObject& game) {
    const bool& stop = game.m1378;
    const ScenarioRequest& asked = game.m_request;
    if (stop) return;
    const bool ingame = game.m_mode->m_name == "INGAME";
    if (ingame) make_shared_effects();
    if (stop) return;
    game.m_board.lock(false);
    make_scenario(asked.m_level, asked.m_scenario);
    if (ingame) take_husks_from_board();
    show_minimap_level(asked.m_level, asked.m_scenario);
    if (stop) return;
    set_magnetic(!game_has_player());
    collect_script_garbage();
    if (stop) return;
    read_scenery(asked.m_level, asked.m_scenario);
    collect_script_garbage();
    if (stop) return;
    game.m_speed_easing.start(game.m_speed, 1.0f, 0.0f, StringId());
    game.m_speed = 1.0f;
    game.end_slow_motion();
    if (stop) return;
    forget_kept_player();
    if (a_player_is_there()) tell_player_of_level();
    if (stop) return;
    if (GameMode* const mode = game.find_mode(String("INGAME"))) mode->m_start_is_forbidden = false;
    if (stop) return;
    drop_sub_areas();
    const bool scripts_are_ready = load_scripts(game);
    if (stop) return;
    read_level_names(level_file(game, ".bmsel"));
    collect_script_garbage();
    if (stop) return;
    drop_level_shapes();
    const bool has_shapes = ingame || game.m_mode->m_name == "MAINMENU";
    if (has_shapes) read_level_walls(level_file(game, ".bmscd"));
    collect_script_garbage();
    if (has_shapes) read_camera_shapes(level_file(game, ".bmscc"));
    collect_script_garbage();
    read_level_surroundings(level_file(game, ""));
    collect_script_garbage();
    read_sub_areas(asked.m_level, StringId(asked.m_scenario.c_str()));
    start_sub_areas();
    collect_script_garbage();
    if (stop) return;
    game.m1398 = 0;
    read_placed_sounds(level_file(game, ".bmsnd"));
    collect_script_garbage();
    if (stop) return;
    read_level_actors(level_file(game, ".bmsld"));
    if (stop) return;
    if (ingame) {
        read_level_blocks(level_file(game, ".bmsbk"));
        light_husk_in_use();
    }
    collect_script_garbage();
    if (stop) return;
    read_level_ways(level_file(game, ".bmsnav"));
    if (stop) return;
    gather_loose_things();
    turn_loose_actors_on();
    if (stop) return;
    remember_level_was_loaded(StringId(asked.m_scenario.c_str()));
    collect_script_garbage();
    if (stop) return;
    fill_entity_store();
    collect_script_garbage();
    // Here the original tidies its memory, when there is a player (0x0017F530).
    if (!game.m_mode || !(game.m_mode->m_name == "CREDITS")) drop_loading_packs(game.m31C);
    enter_first_sub_area(game);
    keep_where_player_is(game);
    if (scripts_are_ready) tell_scripts_of_level(game);
    collect_script_garbage();
    if (asked.m_scenario == "s110_surfaceb") game.m_board.set(StringId("s000_surface").hash(), StringId("s110_surfaceb_discovered"), true);
    turn_scenery_on();
    fade_in(game);
    if (stop) return;
    let_sound_groups_go_on();
    if (stop) return;
    if (asked.m59)
        script::call("CurrentScenario.OnReloaded");
    else   // still the names of the level before: 0x00116450 sets them after this
        script::call("CurrentScenario.OnLoaded", {game.m_level.c_str(), game.m_scenario.c_str()});
    collect_script_garbage();
    game.m_request.m_asked = false;
    if (stop) return;
    delete_entities_going();
    if (stop) return;
    begin_drawing_anew();
    if (stop) return;
    sweep_packs();
    show_camera_asked_for(game);
    if (stop) return;
    game.m17F4 = StringId();
    game.m17F8 = StringId();
    start_player_music();
    hold_level_sounds();
}

void start_scenario(GameObject& game) {
    const String& start = game.m_request.m_start_point;
    tell_shader_of_fade_in();
    // FIX (A): the original waits here for a second (0x0015237C).
    script::call("Scenario.HideLoadingScreen");
    const bool ingame = game.m_mode->m_name == "INGAME";
    put_players_in_scenario();
    collect_script_garbage();
    const bool with_player = first_player_is_there();
    if (with_player) start_player_at(start);
    collect_script_garbage();
    if (ingame && with_player) start_baby();
    tell_minimap_of_start();
    restore_level_things();
    game.m_volatile_board.remove(StringId("LIFE").hash());
    script::call("Scenario.ActivateDefaultCamera", {true});
    set_input_on();
    set_sound_volume(kSoundGroup0, 1.0f, 0.0f);
}

}  // namespace msr::game
