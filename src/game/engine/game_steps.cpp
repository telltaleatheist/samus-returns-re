#include "game/engine/game_steps.h"

namespace msr::game {

void call_script(const char*, std::initializer_list<const char*>) {}
void ask_scripts_to_load(const ScenarioRequest&) {}
void call_slow_motion_function(const String&, const String&) {}
void drop_slow_motion_arguments() {}
void load_start_up_scripts() {}
void read_language_texts() {}
void read_item_drops() {}
void load_item_drop_models() {}
void black_out() {}
void make_transition_fade() {}
void give_renderer_its_callbacks() {}
void load_player_pack() {}
void unload_all(unsigned) {}
void end_cutscenes() {}
void end_item_drops() {}
void close_menus() {}
void drop_entities() {}
float menu_sound_volume() { return 1.0f; }
void pause_sounds_for_menu() {}
bool cutscene_is_loading() { return false; }
void step_cutscenes(float) {}
void load_cutscenes_asked_for() {}
void tell_renderer_of_pause(bool) {}
bool cutscene_is_playing() { return false; }
void set_motion_blur(float) {}
bool free_camera_has_controls() { return false; }
void step_free_camera(float) {}
bool menus_hide_pause_text() { return false; }
void draw_pause_text() {}
void step_menus(float) {}
void step_first_fade(float) {}
void step_second_fade(float) {}
void step_menu_fade(float) {}
void step_transition_fade(float) {}
void step_1218EC(float) {}
void step_1255F8(float) {}
void step_1211E8(float) {}
void step_11483C(float) {}
void step_sound_manager(float) {}
void step_sound_player(float) {}
void turn_off_player_input() {}
bool scenario_needs_no_restart(const String&) { return true; }
void show_loading_screen() {}
void load_scenario(const ScenarioRequest&) {}
void add_and_delete_entities() {}
void step_save_thread(float) {}
void finish_save_or_load() {}
void tell_player_mode_changed(const String&, const String&) {}
void choose_mode_sounds(int32_t) {}
void show_main_layer(bool) {}
bool menus_pause_game() { return false; }
void skip_cutscene() {}
void call_59CD00() {}
void tell_renderer_speed_is_kept() {}

}  // namespace msr::game
