// What the game object and its modes call that isn't ported: each a function with the original's address, that does nothing
// or gives the answer the game has at rest. One that is ported moves to its own file, and its line goes.
// docs/game-object.md has where each stands in the order.
#pragma once

#include "game/base/string.h"
#include "game/engine/fades.h"

namespace msr::game {

struct Texture;
class EntityLists;

EntityLists& game_entities();                  // the game object's lists, made when first needed

// The start and the end.
void read_language_texts();                    // 0x0011F844
void read_item_drops();                        // 0x0011E314: the order by which creatures take their turn to attack
void load_item_drop_models();                  // 0x0012355C: the pictures of the drops, and what each kind gives
void give_renderer_its_callbacks();            // 0x0012BA70 with 0x001143F4, and 0x0013FDA8 with 0x00114434
void unload_all(unsigned what);                // 0x0010D144, with +0x310
void end_cutscenes();                          // ours alone; where the original ends the list of husks (0x001204F8)
void end_item_drops();                         // 0x00123264, 0x00125688
void close_menus();                            // 0x0011F234
void drop_entities();                          // 0x0014428C, 0x0013313C, 0x00130668
void drop_effects();                           // 0x001149F0

// The step.
bool cutscene_is_loading();                    // the byte +0x44 of the object at 0x00113CE8
void step_cutscenes(float delta);              // 0x00120140
void load_cutscenes_asked_for();               // 0x001496D4 for each text in +0x18AC, then the list is emptied
void tell_renderer_of_pause(bool paused);      // the renderer's +0x23D; its +0x20C, the scene's speed, gets the one at 0x0070EBF8
bool cutscene_is_playing();                    // the object at 0x0076F320: one with +0xF4 set, or a text at +0x04
bool cutscene_counts_as_played();              // whether the time played goes on in the one that plays. 0x0059C40C and 0x0059CCC8
void step_played_cutscene(float delta);        // 0x002EDC8C, once in the world's step, while one plays
void count_time_played();                      // by the clock's time since the last step, a second at most. In 0x002513FC, 0x002729B4 and 0x002A68DC
void set_motion_blur(float strength);          // 0x0013D93C, "MOTION_BLUR_LEVEL"
bool free_camera_has_controls();               // 0x00144CE8 (0x001802CC for INGAME), 0x001826E8, 0x0011F074
void step_free_camera(float delta);            // 0x0019B850
bool menus_hide_pause_text();                  // 0x00126AEC, while a widget can have the focus
void draw_pause_text();                        // 0x0012B860, "PAUSED"
void step_menus(float delta);                  // 0x00126DE4, once the manager is started (menus/menu_manager.h)
void step_blocks(float delta);                 // @ 0x001218EC, those of the level that broke: they come back
void step_1255F8(float delta);                 // the drops
void step_1211E8(float delta);                 // a voice with its text, which nothing begins: docs/left-out.md
void step_effects();                           // 0x0011483C, those fired once (graphics/shared_effects.h)
void step_sound_manager(float delta);          // vtable +0x08 of the object at 0x0076F2C8
void step_sound_player(float delta);           // vtable +0x10 of the object at 0x0076F340
void turn_off_player_input();                  // 0x0017F5A0, on the +0x13C of the player at +0xFC
bool scenario_needs_no_restart(const String& scenario);   // 0x0012BD58, which always says yes
void show_loading_screen(bool shown);          // 0x001362DC
void step_entities(float delta);               // 0x0026DBD4, with 1
void step_attack_turns(float delta);           // 0x0027498C, of world/attack_turns.h
void step_shots(float delta);                  // 0x00273E94, of combat/shots.h
void step_pooled_pictures(float delta);        // 0x003A8108, of graphics/picture_pool.h
void add_and_delete_entities();                // 0x00116338
void step_save_thread(float delta);            // 0x0011FC88
void finish_save_or_load();                    // 0x00116CB0

// The sound player's groups: the volume of each, which can go to its new value over time, and holding them.
enum SoundGroup : unsigned { kSoundGroup0 = 0, kSoundGroup5 = 5 };
float sound_volume(SoundGroup group);          // the sound player's +0x1D70, a float for each: the volume now
void set_sound_volume(SoundGroup group, float volume, float seconds);   // 0x0013AF84
void pause_sound_group(SoundGroup group);      // 0x0013B028. Only its streams
void resume_sound_group(SoundGroup group);     // 0x0051D434. The same
void pause_sounds(bool paused);                // 0x001274E8: those of group 0 stand still
void set_music_volume(float volume);           // 0x0013CF08, of the object at 0x0076F2C8, unless its +0x4ED is set
void let_music_volume_change();                // clears that +0x4ED

// The fades.
const Texture* fade_texture();                                       // "gui/textures/white.bctex"
void show_on_top_screen(FadeRectangle& rectangle);                   // 0x0019B1B4, layer 2
void stop_showing(FadeRectangle& rectangle);
bool cutscene_holds_fades();                   // the +0xC44 of the object at 0x0076F320, set while a cutscene is skipped (0x002ECAD4)
void hold_player_input(float seconds);         // 0x00133BD8 with 0, on the +0x13C of the player at +0xFC
void set_picture_color(const FadeColor& color);   // @ 0x00198D28 and 0x001B96EC, with 0: the first of the drawer's two
void reset_picture_colors();                   // both to 0, 0, 0, 1
void tell_player_of_transition(float seconds);   // 0x00592FB4 with 0, on the player at +0xFC
bool transition_camera_is_there();             // 0x00144CE8, 0x001826E8: the camera's controller is of the class of 0x00185948

// The change of mode, and the modes.
void tell_player_mode_changed(const String& previous, const String& next);   // 0x00156B64, each part of the player at +0xFC
void choose_mode_sounds(int32_t number);       // the sound manager's +0x34, then 0x00159934
bool menus_pause_game();                       // 0x0044A2FC, the same
void skip_cutscene();                          // 0x002ED658
void call_59CD00();                            // 0x0059CD00, on the cutscene that plays, with 0x118
void set_menu_blur(float strength);            // 0x0013D93C, "BLUR_LEVEL"
void tell_renderer_of_menu(bool open);         // 0x0013CEE4: the renderer's +0x238
void call_449AE0();                            // on the menu system: its +0xE28 to 0, +0xE30 to 1
bool time_is_displaced();                      // 0x0070EBF8 isn't 1, and the player has a CPhaseDisplacementComponent
void show_displaced_time(bool shown);          // 0x00403E9C on that component, with 1
void close_debug_menu();                       // 0x001A4D30, then 0x004563F4 with 1
void tell_renderer_speed_is_kept();            // the renderer's +0x20C, set to 1 at 0x0026BEE0

// Entering and leaving the main menu, and asking for a scenario. docs/menus.md, "What the title still misses".
void call_39AEC4();                            // 0x0039AEC4 with 0: a shader's number, on the object at 0x0076F2A0 (made by 0x00122E90)
void hold_surroundings(bool on);                // 0x0051D388 with 5: the streams of the surroundings
void read_profile();                           // 0x0026E958
void read_save_summaries();                    // 0x0026FAA8
void make_main_camera();                       // 0x0026C724 with "MainCamera"
void show_minimap_board();                     // 0x001AE62C and 0x0018F934: the map writes into m_board where she has been

// In graphics/frame_drawing.cpp, with the drawing's one object: the scene's first pass, which has the world.
void let_world_move(bool moves);               // @ 0x0019B2E4 with pass 0: whether its objects step. They are drawn either way
void step_world(float delta);                  // @ 0x00591684 with pass 0

}  // namespace msr::game
