// The native functions that are the script host's own, for the lists (natives_*.cpp).
#pragma once
#include "game/script/natives.h"

namespace msr::script {

// For the many whose original only does this.
int does_nothing(lua_State* L);
int answers_no(lua_State* L);
int answers_yes(lua_State* L);

int do_file(lua_State* L);                  // @ 0x002216A4
int import_library(lua_State* L);           // @ 0x0022BBF0
int import_library_with_name(lua_State* L); // @ 0x0023A818
int release_library(lua_State* L);          // @ 0x0022CE68
int release_all_libraries(lua_State* L);    // @ 0x0023CEF8
int reload_scripts(lua_State* L);           // @ 0x0022FED4
int log_message(lua_State* L);              // @ 0x002471FC, and the same at 0x00222A0C and 0x00223998

int add_sf(lua_State* L);        // @ 0x00220250
int add_psf(lua_State* L);       // @ 0x00221678
int add_guisf(lua_State* L);     // @ 0x002237A8
int del_sf(lua_State* L);        // @ 0x00220284
int del_sf_by_id(lua_State* L);  // @ 0x00224B30

int call_at_slow_motion_end(lua_State* L);        // @ 0x00233B50
int call_at_slow_motion_end_with(lua_State* L);   // @ 0x0024296C

int add_camera_fx_preset(lua_State* L);              // @ 0x002311F4
int play_camera_fx_preset(lua_State* L);             // @ 0x002340B8
int play_directional_camera_fx_preset(lua_State* L); // @ 0x00243D84
int play_music_stream(lua_State* L);                 // @ 0x0022DF04
int play_music_stream_on_save_station(lua_State* L);   // @ 0x002431F4
// In credits_functions.cpp.
int show_end_game_credits(lua_State* L);             // @ 0x00234A08
int is_credits_disabled(lua_State* L);               // @ 0x00232A88
int show_credits(lua_State* L);                      // @ 0x00228470
int add_credits_diorama(lua_State* L);               // @ 0x00231264
int save_game_complete(lua_State*);                  // @ 0x0022FFB8
int is_game_completed(lua_State* L);                 // @ 0x0022D8E4
int set_game_completed_on_ridley_dead(lua_State* L); // @ 0x0024345C
int get_game_completed_on_ridley_dead(lua_State* L); // @ 0x00242F10
int go_to_main_menu(lua_State*);                     // @ 0x00229858

// In music_functions.cpp.
int play_music(lua_State* L);                        // @ 0x00224E10
int play_music_from_loop_start(lua_State* L);        // @ 0x0023CDEC
int play_music_from_second(lua_State* L);            // @ 0x00235F40
int play_loading_music(lua_State* L);                // @ 0x0022FDDC
int play_custom_music(lua_State* L);                 // @ 0x0022DC04
int play_stream(lua_State* L);                       // @ 0x00226BDC
int play_loading_stream(lua_State* L);               // @ 0x00232CD0
int stop_music(lua_State* L);                        // @ 0x00224FAC
int stop_music_with_fade(lua_State* L);              // @ 0x00233350
int stop_stream(lua_State* L);                       // @ 0x00226E28
int fade_out_stream(lua_State* L);                   // @ 0x0022B988
int set_music_volume(lua_State* L);                  // @ 0x0022D1B4
int enable_music(lua_State* L);                      // @ 0x00227958
int is_music_enabled(lua_State* L);                  // @ 0x0022C7A4
int is_music_playing(lua_State* L);                  // @ 0x0022C7F0
int set_in_game_music_state(lua_State* L);           // @ 0x0023630C
int set_camera_enemy(lua_State* L);                  // @ 0x0022CF94
int play_current_environment_music(lua_State*);      // @ 0x00240D84
int set_sub_area_environment_locked(lua_State* L);   // @ 0x00242588
int play_current_environment_sound(lua_State*);      // @ 0x00240DC4
int stop_environment_sound(lua_State*);              // @ 0x002379C4
int enable_environment_sounds(lua_State* L);         // @ 0x0023D9C4
int is_environment_sound_enabled(lua_State* L);      // @ 0x0023F3C0
int pause_environment(lua_State* L);                 // @ 0x0022FCC0
int set_environment_volume(lua_State* L);            // @ 0x0023784C
int set_loading_screen(lua_State* L);                // @ 0x0023036C
int set_effects_silent(lua_State* L);                // @ 0x002283CC
int play_camera_animation(lua_State* L);             // @ 0x00235E30
int play_relative_camera_animation(lua_State* L);    // @ 0x00240E04
int set_current_environment_preset(lua_State* L);             // @ 0x002424AC
int set_collision_camera_locked(lua_State* L);                // @ 0x0023EC88
int set_collision_camera_transition_override(lua_State* L);   // @ 0x002454BC
int add_husk(lua_State* L);                          // @ 0x00222750
int set_default_path(lua_State* L);                  // @ 0x0022CFEC
int reveal_tiles_mode(lua_State* L);                 // @ 0x00233E40
int set_reveal_tiles_mode(lua_State* L);             // @ 0x00234944
int block_hits_are_locked(lua_State* L);             // @ 0x00244A4C
int set_block_hits_locked(lua_State* L);             // @ 0x00244AF8
int enable_drops_attraction(lua_State* L);           // @ 0x00242D5C
int drops_are_attracted(lua_State* L);               // @ 0x00244A70
int drops_attraction_radius(lua_State* L);           // @ 0x0024445C
int set_boss_checkpoints(lua_State* L);              // @ 0x0023CF5C
int open_boss_doors(lua_State*);                     // @ 0x0024565C
int set_drops_attraction_radius(lua_State* L);       // @ 0x00244768
int set_first_statue_played(lua_State* L);           // @ 0x0023DFB0
int drops_attraction_acceleration(lua_State* L);     // @ 0x002453F0
int set_drops_attraction_acceleration(lua_State* L); // @ 0x0024557C
int take_all_drops(lua_State* L);                    // @ 0x0023AD78
int set_scenario_blackboard_section(lua_State* L);   // @ 0x00244840
int add_blackboard_package(lua_State* L);            // @ 0x0022EB64
int set_default_blackboard_package(lua_State* L);    // @ 0x0023D844
int save_game(lua_State* L);                         // @ 0x002239EC
int save_new_game(lua_State* L);                     // @ 0x00228314
int load_scenario(lua_State* L);                     // @ 0x00229AB0
int previous_load_was_reload(lua_State* L);          // @ 0x0023ADDC
int previous_game_mode(lua_State* L);                // @ 0x00235928
int reset_total_play_time(lua_State* L);             // @ 0x002343C0
int get_from_game_blackboard_section(lua_State* L);  // @ 0x00242DE0
int launch_cutscene(lua_State* L);                   // @ 0x0022C964
int change_cutscene(lua_State* L);                   // @ 0x0022C400
int add_entity_to_update_in_cutscene(lua_State* L);  // @ 0x002408B0
int remove_entity_to_update_in_cutscene(lua_State* L);   // @ 0x002446DC
int is_cutscene_playing(lua_State* L);               // @ 0x00232AF8

int lock_map(lua_State* L);                          // @ 0x00234038
int unlock_map(lua_State* L);                        // @ 0x00238160
int show_elevator_on_map(lua_State* L);              // @ 0x00244E84
int visit_all_of_map(lua_State* L);                  // @ 0x00240A88
int visit_all_of_map_with(lua_State* L);             // @ 0x002443E0
int visit_and_scan_all_of_map(lua_State* L);         // @ 0x00244FB8
int update_items_on_map(lua_State* L);               // @ 0x00243714
int update_items_on_map_at(lua_State* L);            // @ 0x0024490C
int update_signs_on_map(lua_State* L);               // @ 0x00244F38
int update_signs_on_map_at(lua_State* L);            // @ 0x002451AC
int open_way_on_map_to_right(lua_State* L);          // @ 0x00245704
int open_way_on_map_to_left(lua_State* L);           // @ 0x00245680
int progress_on_map(lua_State* L);                   // @ 0x0023FC7C
int show_all_of_maps(lua_State* L);                  // @ 0x00240F60

int entity(lua_State* L);                            // @ 0x00224C84
int set_player_input_enabled(lua_State* L);          // @ 0x0023AF9C
int set_entity_action(lua_State* L);                 // @ 0x0022E49C
int disable_entity(lua_State* L);                    // @ 0x0022B7E4
int create_logic_camera(lua_State* L);               // @ 0x00231E6C
int delete_logic_camera(lua_State* L);               // @ 0x00231FA4
int exists_logic_camera(lua_State* L);               // @ 0x0023209C

int toggle_pause(lua_State* L);                      // @ 0x002285E8
int set_game_mode_start_button_forbidden(lua_State* L); // @ 0x00244C68
int teleport_entity_to_landmark(lua_State* L);       // @ 0x0023EF34
int landmark_position(lua_State* L);                 // @ 0x0023587C

int player(lua_State* L);                            // @ 0x00224D14
int default_player(lua_State* L);                    // @ 0x0022FB40
int secondary_player(lua_State* L);                  // @ 0x00233E88
int boss(lua_State* L);                              // the last that came out of the store. @ 0x0022283C
int scenario_blackboard_section(lua_State* L);       // @ 0x002444F8
int player_info(lua_State* L);                       // @ 0x0022BAC8
int varia_suit_on(lua_State* L);                     // @ 0x0022C6D0
int gravity_suit_on(lua_State* L);                   // @ 0x0022FBD4
int enable_entity(lua_State* L);                     // @ 0x0022927C
int delete_entity(lua_State* L);                     // @ 0x002291F8
int enable_trigger(lua_State* L);                    // @ 0x0022B8C8
int disable_trigger(lua_State* L);                   // @ 0x0022C580
int entities_inside_trigger(lua_State* L);           // @ 0x0023E554
int is_entity_inside_trigger(lua_State* L);          // @ 0x0023A8D8
int set_arena_default_group(lua_State* L);           // @ 0x0023F610
int set_arena_group(lua_State* L);                   // @ 0x002401E0
int set_arena_another_group(lua_State* L);           // @ 0x00245144
int is_pool_activated(lua_State* L);                 // @ 0x0022D938
int on_dna_mech_approached(lua_State* L);   // @ 0x00235A78
int increment_metroid_total_count(lua_State* L);     // @ 0x0023FDD4
int on_teleport_approached(lua_State* L);            // @ 0x00237778
int saturate_spawn_group(lua_State* L);              // @ 0x002343E0
int desaturate_spawn_group(lua_State* L);            // @ 0x00236FF4
int entity_from_spawn_point(lua_State* L);           // @ 0x0023DB50
int add_made_entity_to_update_in_cutscene(lua_State* L);      // @ 0x002455E8
int remove_made_entity_to_update_in_cutscene(lua_State* L);   // @ 0x00245874
int on_melee_tutorial(lua_State* L);                 // @ 0x0022DB04
int on_primary_guns_changed(lua_State* L);           // @ 0x002445DC
int set_postprocess_enabled(lua_State* L);           // @ 0x0023AFFC
int get_postprocess_enabled(lua_State* L);           // @ 0x0023A59C
int set_slanted_view(lua_State* L);                  // how far a camera sees that looks aslant, 0 and less as far as others. @ 0x0023B03C
int get_slanted_view(lua_State* L);                  // @ 0x0023A64C
int set_entity_effect_enabled(lua_State* L);         // @ 0x00234670
int play_entity_sound(lua_State* L);                 // @ 0x0022DD0C
int play_entity_sound_continue_on_dead(lua_State* L); // @ 0x00243DF8
int play_entity_loop(lua_State* L);                  // @ 0x0022CD60
int play_entity_gui_sound(lua_State* L);             // @ 0x0023412C
int play_sound(lua_State* L);                        // @ 0x00224F18
int play_gui_sound(lua_State* L);                    // @ 0x00229C40
int play_sound_at(lua_State* L);                     // @ 0x00229CD4
int preload_sound(lua_State* L);                     // @ 0x00229DB0
int set_entity_sound_pitch(lua_State* L);            // @ 0x002361A0
int set_entity_sound_volume(lua_State* L);           // @ 0x00233088
int play_entity_gui_loop(lua_State* L);              // @ 0x00232BC0
int stop_entity_sound(lua_State* L);                 // @ 0x0022E778
int set_sub_area_current_setup(lua_State* L);        // @ 0x0023D268
int set_sub_area_enabled(lua_State* L);              // @ 0x002331FC
int set_sub_area_locked(lua_State* L);               // @ 0x002303D8
int set_sub_areas_preferred_transition_type(lua_State* L); // @ 0x00245014
int set_scene_group_enabled_by_name(lua_State* L);   // @ 0x0024038C
int set_scenario_item_enabled_by_name(lua_State* L); // @ 0x002434A0
int hide_scenario_item_by_name(lua_State* L);        // @ 0x0023CBC8
int get_scene_group_enabled_by_name(lua_State* L);   // @ 0x0023FD4C
int get_from_game_blackboard(lua_State* L);          // @ 0x0023A320
int write_to_game_blackboard(lua_State* L);          // @ 0x0023B0E8
int write_to_game_blackboard_section(lua_State* L);  // @ 0x0024376C
int unlock_amiibo_menu(lua_State* L);                // @ 0x002305B8
int lock_aeion_reserve_tank(lua_State* L);           // @ 0x00237714
int update_legend_special_energy_cloud(lua_State* L); // @ 0x002448B8
int update_legend_special_energy_bestowal_statue(lua_State* L); // @ 0x002457EC

int item_amount(lua_State* L);                       // @ 0x0022B9D0
int set_item_amount(lua_State* L);                   // @ 0x0022BD5C
int has_item(lua_State* L);                          // @ 0x00222908
int set_item(lua_State* L);                          // @ 0x00222A3C
int reset_player_from_blackboard(lua_State* L);      // @ 0x00240168
int force_convert_to_samus(lua_State* L);            // @ 0x002353F4
int player_section_name(lua_State* L);               // @ 0x002444B8

int fade_out(lua_State* L);                    // @ 0x002227D0
int fade_out_behind_menus(lua_State* L);       // @ 0x00224BD0
int fade_in(lua_State* L);                     // @ 0x0022179C
int set_scenario_fade_in_time(lua_State* L);   // @ 0x002458E8
int transition_fade_out(lua_State* L);         // @ 0x00233560
int transition_fade_in(lua_State* L);          // @ 0x0023055C
int step_first_fade(lua_State* L);             // @ 0x00234078
int is_in_fade_out(lua_State* L);              // @ 0x0022810C

int add_sprite_sheet(lua_State* L);             // @ 0x0022B52C
int add_sprite_sheet_item(lua_State* L);        // @ 0x00230D3C
int set_sprite_sheet_item_frame(lua_State* L);  // @ 0x00244CF8
int set_sprite_sheet_item_alias(lua_State* L);      // @ 0x0023C1E0
int destroy_sprite_sheet_item_alias(lua_State* L);  // @ 0x0023FA2C
int destroy_sprite_sheet(lua_State* L);          // @ 0x00230FC8
int sprite_sheet_item_props(lua_State* L);       // @ 0x0023BE8C
int create_shape(lua_State* L);                  // @ 0x00225E94
int load_shapes(lua_State* L);                   // @ 0x00224AA0
int add_symbol_table(lua_State* L);                 // @ 0x0022B5DC
int add_symbol_glyph_table(lua_State* L);           // @ 0x00233660

int get_widget(lua_State* L);                // @ 0x0022D49C, 0x0022E8E0
int make_widget(lua_State* L);               // @ 0x00236B5C
int make_widget_in(lua_State* L);            // @ 0x0023394C
int make_composition(lua_State* L);          // @ 0x002352B0
int create_hud_root(lua_State* L);           // @ 0x00228A10
int set_properties(lua_State* L);            // @ 0x00229190, and the same at 0x00239D74
int set_sprite_second_color(lua_State* L);   // @ 0x00240844
int set_sprite_smooth(lua_State* L);         // @ 0x00239DE4
int set_label_text(lua_State* L);            // @ 0x002278D8
int leave_hud(lua_State* L);                 // @ 0x0022D88C, 0x0024511C, 0x002450FC
int set_elevator(lua_State* L);              // @ 0x0022ED00
int show_ride(lua_State* L);                 // @ 0x002450D8
int show_new_item(lua_State* L);             // @ 0x00235964
int show_new_ability(lua_State* L);          // @ 0x00243C64
int show_ride_again(lua_State* L);           // @ 0x0024280C
int end_ride(lua_State* L);                  // @ 0x00242894
int come_back_to_hud(lua_State* L);          // @ 0x00233EB4
int come_back_from_ride(lua_State* L);       // @ 0x002427D0
int lock_all_panels(lua_State* L);           // @ 0x002450A8
int lock_panels(lua_State* L);               // @ 0x00237674
int unlock_panels(lua_State* L);             // @ 0x00235984
int keep_lock_from_abilities(lua_State* L);  // @ 0x00245B4C
int show_aeion_at_once(lua_State* L);        // @ 0x0023F5B0
int fill_aeion(lua_State* L);                // @ 0x0023F5D0
int grow_aeion_as_ever(lua_State* L);        // @ 0x0023F5F0
int bring_aeion_back(lua_State* L);          // @ 0x002401B4
int launch_message(lua_State* L);            // @ 0x002290DC
int start_melee_tutorial(lua_State* L);      // @ 0x002311D0
int end_melee_tutorial(lua_State* L);        // @ 0x0022D478
int start_melee_reminder(lua_State* L);      // @ 0x0023F2D4
int end_melee_reminder(lua_State* L);        // @ 0x0023D8B0
int force_end_melee_reminder(lua_State* L);  // @ 0x00242830
int launch_message_item(lua_State* L);       // @ 0x0023DF28
int launch_message_power_up(lua_State* L);   // @ 0x00240798
int launch_message_ability(lua_State* L);    // @ 0x00240690
int launch_message_sequence(lua_State* L);   // @ 0x00236C40
int set_music_and_sounds_in_menu(lua_State* L);   // @ 0x0023DDFC
int main_menu_go_to_state(lua_State* L);     // @ 0x0022ED88
int let_hud_follow(lua_State* L);            // @ 0x002439B0
int force_metroid_radar(lua_State* L);       // @ 0x00243CF8
int let_metroid_radar_go(lua_State* L);      // @ 0x00240D48
int is_metroid_radar_heard(lua_State* L);    // @ 0x0023FE74
int let_metroid_radar_be_heard(lua_State* L);   // @ 0x0023DA24
int keep_hud_away(lua_State* L);             // @ 0x0024443C
int add_font(lua_State* L);                  // @ 0x0022157C
int get_language(lua_State* L);              // @ 0x00233DC0

}  // namespace msr::script
