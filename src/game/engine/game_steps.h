// What the game object and its modes call that isn't ported: each a function with the original's address, that does nothing
// or gives the answer the game has at rest. One that is ported moves to its own file, and its line goes.
// docs/game-object.md has where each stands in the order.
#pragma once
#include <initializer_list>

#include "game/base/string.h"

namespace msr::game {

struct ScenarioRequest;

// Scripts.
void call_script(const char* function, std::initializer_list<const char*> texts = {});   // 0x0018406C
// 0x0018406C, "guicallbacks.OnLoadScenarioRequest": level, scenario, start point, false
void ask_scripts_to_load(const ScenarioRequest& request);
// the second half of 0x00143A60: with the object's +0x3AC as arguments
void call_slow_motion_function(const String& function, const String& kinds);
void drop_slow_motion_arguments();             // 0x00194DDC on +0x3AC
void load_start_up_scripts();                  // 0x00134F7C, for each of the seven

// The start and the end.
void read_language_texts();                    // 0x0011F844
void read_item_drops();                        // 0x0011E314
void load_item_drop_models();                  // 0x0012355C
void black_out();                              // 0x0014369C: the first fade to black, with a length of 0
void make_transition_fade();                   // 0x001205F4, kept at +0x7B4
void give_renderer_its_callbacks();            // 0x0012BA70 with 0x001143F4, and 0x0013FDA8 with 0x00114434
void load_player_pack();                       // 0x0012F7F4
void unload_all(unsigned what);                // 0x0010D144, with +0x310
void end_cutscenes();                          // 0x001204F8
void end_item_drops();                         // 0x00123264, 0x00125688
void close_menus();                            // 0x0011F234
void drop_entities();                          // 0x0014428C, 0x0013313C, 0x00130668

// The step.
float menu_sound_volume();                     // the sound player's +0x1D70
void pause_sounds_for_menu();                  // 0x001274E8, 0x0013B028, 0x0013AF84
bool cutscene_is_loading();                    // the byte +0x44 of the object at 0x00113CE8
void step_cutscenes(float delta);              // 0x00120140
void load_cutscenes_asked_for();               // 0x001496D4 for each text in +0x18AC, then the list is emptied
void tell_renderer_of_pause(bool paused);      // the renderer's +0x23D; its +0x20C gets the 1 at 0x0070EBF8
bool cutscene_is_playing();                    // the object at 0x0076F320: one with +0xF4 set, or a text at +0x04
void set_motion_blur(float strength);          // 0x0013D93C, "MOTION_BLUR_LEVEL"
bool free_camera_has_controls();               // 0x00144CE8 (0x001802CC for INGAME), 0x001826E8, 0x0011F074
void step_free_camera(float delta);            // 0x0019B850
bool menus_hide_pause_text();                  // 0x00126AEC
void draw_pause_text();                        // 0x0012B860, "PAUSED"
void step_menus(float delta);                  // 0x00126DE4
void step_first_fade(float delta);             // 0x001152EC on +0x75C
void step_second_fade(float delta);            // 0x001152EC on +0x78C
void step_menu_fade(float delta);              // 0x0012BBCC on +0x744
void step_transition_fade(float delta);        // 0x00120558 on +0x7B4, once it is made
void step_1218EC(float delta);                 // on +0x13D0
void step_1255F8(float delta);
void step_1211E8(float delta);
void step_11483C(float delta);
void step_sound_manager(float delta);          // vtable +0x08 of the object at 0x0076F2C8
void step_sound_player(float delta);           // vtable +0x10 of the object at 0x0076F340
void turn_off_player_input();                  // 0x0017F5A0, on the +0x13C of the player at +0xFC
bool scenario_needs_no_restart(const String& scenario);   // 0x0012BD58, which always says yes
void show_loading_screen();                    // 0x001362DC
void load_scenario(const ScenarioRequest& request);   // 0x00116450
void add_and_delete_entities();                // 0x00116338
void step_save_thread(float delta);            // 0x0011FC88
void finish_save_or_load();                    // 0x00116CB0

// The change of mode, and the modes.
void tell_player_mode_changed(const String& previous, const String& next);   // 0x00156B64, on the player at +0xFC
void choose_mode_sounds(int32_t number);       // the sound manager's +0x34, then 0x00159934
void show_main_layer(bool shown);              // 0x005E1160, 0x0019B2E4: only when it isn't so already
bool menus_pause_game();                       // 0x0044A2FC
void skip_cutscene();                          // 0x002ED658
void call_59CD00();                            // 0x0059CD00, on the cutscene that plays, with 0x118
void tell_renderer_speed_is_kept();            // the renderer's +0x20C, set to 1 at 0x0026BEE0

}  // namespace msr::game
