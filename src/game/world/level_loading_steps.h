// What the loading of a level calls, each a function with the original's address. One that isn't ported says so once in the log and
// does nothing. docs/level-loading.md has the order, and what each is.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"

namespace msr::file {
struct Files;
}

namespace msr::game {

// What the loading needs of the program: the devices with the packs. Between the two a level can be loaded.
void mount_player_pack();                      // the one that lasts, at the start of the program. @ 0x0012F7F4, with 1 and 0
void unload_players();                         // they go, and their packs, as the program goes on to another mode. The end of 0x0010D144
void mount_suits_for_credits();                // those of the usual game, even in Fusion Mode, and what players are made of. @ 0x00261AE0
void drop_all_players();                       // without their packs, as the credits begin. 0x00130668
void begin_level_loading(file::Files& files);
void end_level_loading();                      // before the game object's entities go

void collect_script_garbage();                 // @ 0x0015C2D4, between the steps; game/lua/script_garbage.h

// Around the loading (0x00116450).
void take_player_out_of_scenario();            // @ 0x00157370, the first player, when it is in this scenario
void take_players_out_of_scenario();           // each of the three, when it is in this one. The first part of 0x0027067C
void stop_level_sounds();                      // 0x001511E0, on the sound player
bool cutscenes_let_music_end();                // 0x00158E38: +0x39 of the object at 0x0076F268 is 0
void end_music(float seconds);                 // 0x00172CA4, with 2 and all ten groups
void reset_12F4EC();                           // 0x0012F4EC, on the object at 0x0076F220
void unload_level_script(const String& name);  // 0x0014AD28
void make_player();                            // @ 0x00130444
void mount_level_packs(const StringId& set);   // @ 0x00132EF8
bool level_is_there();                         // the game's +0x318
void drop_loading_packs(const StringId& set);  // @ 0x001335C0: their _discardables
void sweep_packs();                            // @ 0x0016D428
void let_camera_go();                          // 0x0017F5A0 with 1, 0x0013455C, 0x001344BC, on the camera entity's part
void drop_delayed_calls();                     // @ 0x0014E320
void tell_sounds_of_loading(bool loading);     // the sound player's +0x1CC5
void begin_drawing_anew();                     // @ 0x0013EFC8, with 3 or 0
void settle_15CF18();                          // 0x0015CF18, on the object at 0x0076F228, after its +0x84 is 0

// A level is taken down (0x00132594, 0x001329FC); level_leaving.h.
void let_effects_go();                         // 0x0014322C
void drop_camera_controls();                   // 0x00148C88
void delete_entities_waiting();                // 0x001447DC
void forget_who_steps_in_cutscenes();          // the list at +0x34 of the cutscenes, inline
String name_of_level();                        // the scenario's; "" without a level
void stop_sounds_of_players();                 // of the first and the second. 0x0019B834
void empty_scenario();                         // 0x00158234, 0x00158518
void forget_level_of_camera();                 // its vtable +0x80
void forget_flying_drops();                    // 0x0014DF28
void drop_level();                             // the scenario and all that is there with it. 0x00175A28, and the scenario's vtable +0x04
void delete_all_but_players();                 // 0x0013313C
void empty_entity_store();                     // 0x00134E8C
void put_minimap_away();                       // 0x00150F94

// The files (0x00130790).
void make_shared_effects();                    // 0x00142D10: INGAME's particles, at 0x0076F218
void make_scenario(const String& level, const String& scenario);   // @ 0x00158614
void take_husks_from_board();                  // 0x0014A93C, INGAME: the list at 0x0076F278, from m_board
void show_minimap_level(const String& level, const String& scenario);   // 0x001BB780, 0x00150980, when there is a minimap
void set_magnetic(bool on);                    // 0x001741D0, "Magnetic" of the renderer
void read_scenery(const String& level, const String& scenario);   // 0x00175B10, .bmssd
void forget_kept_player();                     // 0x001438B8, on the game's +0x100: held_player.h
void tell_player_of_level();                   // @ 0x00156BB8, on the player, or the first: each part's table +0x50
void drop_sub_areas();                         // 0x00145B6C
bool load_level_script(const String& path, const String& name);   // @ 0x00134F7C, without calling its main
void read_level_names(const String& path);     // 0x00166510, .bmsel
void drop_level_shapes();                      // @ 0x001579B4
void read_level_walls(const String& path);     // @ 0x001573BC, .bmscd
void read_camera_shapes(const String& path);   // @ 0x00157C80, .bmscc
void read_level_surroundings(const String& path);   // 0x0014B4CC: .bmsev, .bmses and .bmsem, whose endings it adds
void read_sub_areas(const String& level, const StringId& scenario);   // @ 0x001465BC
void start_sub_areas();                        // @ 0x00146058, with m_board
void read_placed_sounds(const String& path);   // 0x00157940, .bmsnd
void read_level_actors(const String& path);    // @ 0x00157910, .bmsld
void read_level_blocks(const String& path);    // 0x0014B6DC, 0x0014C6A8, .bmsbk
void light_husk_in_use();                      // 0x00163D3C, 0x00179E9C
void read_level_ways(const String& path);      // 0x00157320, .bmsnav
void gather_loose_things();                    // @ 0x0015E808, and 0x00161094 for blocks: what no sub-area has, in groups of their own
void turn_loose_actors_on();                   // @ 0x001462D4, with 1
void remember_level_was_loaded(const StringId& scenario);   // 0x001521DC, 0x001445DC: in capitals, in the game's list at +0x7BC
void fill_entity_store();                      // 0x0014A814, 0x00184CE4: shots and the like, some made ahead of each class that says so
bool start_point_is_there(const String& name);   // @ 0x001BB540, among the level's actors
bool game_has_player();                        // the one that plays
bool a_player_is_there();                      // that one, or the first
void put_player_at(const String& start_point);   // 0x00131C94 to 0x00131D9C: placed, and into the sub-area that is there
bool has_one_sub_area();                       // the sub-areas' +0x144 is 1
void enter_only_sub_area();                    // @ 0x00145920, with 0
void reset_player();                           // @ 0x00144938, which calls guicallbacks.OnPlayerReinit
void turn_scenery_on();                        // 0x00145B90
void let_sound_groups_go_on();                 // 0x001510D8, all six
void delete_entities_going();                  // @ 0x0014428C
void show_level_camera(const String& name);    // 0x0019D5E4, or the game's +0x1810, then 0x00162564
bool camera_is_there();                        // the entity of 0x00144CE8 has its part
void start_player_music();                     // 0x001544DC, with a player, when the scenario's +0x370 is set
void hold_level_sounds();                      // 0x0017A7BC, 0x0016CBF4 with 1

// The start (0x0012F9F0).
void tell_shader_of_fade_in();                 // 0x0013D93C, "ACTIVATE_FADE_IN"
void put_players_in_scenario();                // @ 0x001D7F6C, the first, the second and the third
bool first_player_is_there();
void start_player_at(const String& start_point);   // 0x0012FB34 to 0x0012FF70: made new, placed, faced and shown
void start_baby();                             // 0x0014DF74, INGAME: by the player's part of the name "BABYHATCHLINGCREATION"
void tell_minimap_of_start();                  // 0x0014F5AC, when there is a minimap
void restore_level_things();                   // the fights that are spread over several caves. 0x0015D704, on the scenario's +0x54
void set_input_on(bool on);                    // @ 0x0013C4F8

}  // namespace msr::game
