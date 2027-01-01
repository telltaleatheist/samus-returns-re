#include "game/engine/game_steps.h"

#include "game/camera/camera_component.h"
#include "game/combat/shots.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/saving.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/menu_manager.h"
#include "game/minimap/minimap.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/text/texts.h"
#include "game/world/attack_turns.h"
#include "game/world/blocks.h"
#include "game/world/cutscene.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/flying_drops.h"
#include "game/world/input_component.h"
#include "game/world/level_loading_steps.h"
#include "game/world/life_component.h"
#include "game/world/phase_drift.h"
#include "game/world/player_info.h"
#include "game/world/sound_there.h"

namespace msr::game {

EntityLists& game_entities() {
    if (!g_game->m_entities) g_game->m_entities = new EntityLists(g_game->m_game_time);
    return *g_game->m_entities;
}

void read_language_texts() {
    if (text::g_texts) text::g_texts->start(text::g_console_language);
}

void read_item_drops() {}
void load_item_drop_models() { flying_drops().make_pictures(), flying_drops().read_amounts(); }
void give_renderer_its_callbacks() {}
void unload_all(unsigned what) {
    flying_drops().forget();                         // in 0x001329FC, as the next two
    if (g_minimap) g_minimap->put_away();
    unload_scenario();
    if (what & 2) g_game->m_volatile_board.clear();
    unload_players();
}
void end_cutscenes() { g_cutscenes.end(); }
void end_item_drops() {}
void close_menus() {}
void drop_entities() {
    delete g_game->m_entities;
    g_game->m_entities = nullptr;
    delete g_game->m_player_info;
    g_game->m_player_info = nullptr;
}
void drop_effects() { end_shared_effects(); }
bool cutscene_is_loading() { return false; }
void step_cutscenes(float) {}
void load_cutscenes_asked_for() {}
void tell_renderer_of_pause(bool paused) {
    if (g_frame_drawing) g_frame_drawing->m_paused = paused, g_frame_drawing->m_speed = g_time_speed;
}
bool cutscene_is_playing() { return g_cutscenes.plays(); }
bool cutscene_counts_as_played() { return g_cutscenes.take().counts_as_played(); }
void step_played_cutscene(float delta) { g_cutscenes.step(delta); }
void count_time_played() {
    const float passed = g_clock->elapsed_seconds();
    g_game->m_time_played += 1.0f < passed ? 1.0f : passed;
}
void set_motion_blur(float) {}
bool free_camera_has_controls() { return false; }
void step_free_camera(float) {}
bool menus_hide_pause_text() { return g_menus && g_menus->m_focus_list.m_count != 0; }
void draw_pause_text() {}
void step_menus(float delta) { if (g_menus && g_menus->m_root) g_menus->step(delta); }
// Only while the player lives, which the life part would say (its +0x51 isn't 2).
void step_blocks(float delta) {
    const CEntity* const player = game_entities().m_player.get();
    const auto* const life = player ? life_of(*player) : nullptr;
    if (g_level_blocks && player && !(life && life->is_dead())) g_level_blocks->step(delta);   // FIX (A): without a life the original reads through null
}
void step_1255F8(float delta) { flying_drops().step(delta); }
void step_1211E8(float) {}
void step_effects() { shared_effects().step(); }
void step_sound_manager(float delta) {
    if (g_music) g_music->step(delta);
}
void step_sound_player(float delta) {
    if (g_sounds) g_sounds->step(delta);
}
void turn_off_player_input() {}
bool scenario_needs_no_restart(const String&) { return true; }
// Left out: the screen itself.
void show_loading_screen(bool shown) {
    if (g_music) g_music->load(shown);
}
void step_attack_turns(float delta) { attack_turns().step(delta); }
void step_shots(float delta) { g_shots.step(delta); }
void step_pooled_pictures(float delta) { picture_pool().step(delta); }

static void place_the_ear(const CEntity& camera, const CEntity& player) {
    const auto* const its = dynamic_cast<const CCameraComponent*>(camera.way(Way::kCamera));
    if (!its) return;
    if (Vector3 looks_at; its->ear(&g_ear, &looks_at)) return place_sound_ear(g_ear, looks_at);
    place_ear(its->position(), player.place.place(), g_game->m_ear_distance);
    const Vector3 looks = its->direction();
    place_sound_ear(g_ear, {g_ear.x + looks.x * 100, g_ear.y + looks.y * 100, g_ear.z + looks.z * 100});
}

void step_entities(float delta) {
    game_entities().step(delta, true, g_game->m_mode->m_name == "MAINMENU", cutscene_is_playing, [] { change_player(*g_game, game_entities()); }, place_the_ear);
}
void add_and_delete_entities() { game_entities().settle(); }
void step_save_thread(float) { saving().step(); }
void finish_save_or_load() { saving().tell(); }
float sound_volume(SoundGroup group) { return g_sounds ? g_sounds->group_volume(sound::Group(group)) : 1.0f; }
void set_sound_volume(SoundGroup group, float volume, float seconds) {
    if (g_sounds) g_sounds->set_group_volume(sound::Group(group), volume, seconds);
}
void pause_sound_group(SoundGroup group) {
    if (g_sounds) g_sounds->streams().pause_group(sound::Group(group));
}
void resume_sound_group(SoundGroup group) {
    if (g_sounds) g_sounds->streams().go_on(sound::Group(group));
}
void pause_sounds(bool paused) {
    if (g_sounds) g_sounds->hold_groups(1u << sound::kEffects, paused);
}
void set_music_volume(float volume) {
    if (g_music) g_music->set_volume(volume);
}
void let_music_volume_change() {
    if (g_music) g_music->m_volume_is_kept = false;
}
bool cutscene_holds_fades() { return g_cutscenes.is_skipping(); }
void hold_player_input(float seconds) {
    const CEntity* const player = game_entities().m_player.get();
    if (auto* const input = player ? static_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr) input->ignore_all_for(seconds, false);
}
void set_picture_color(const FadeColor& c) {
    if (g_drawer) g_drawer->set_picture_color(0, {c.r, c.g, c.b, c.a});
}
void reset_picture_colors() {
    if (g_drawer) g_drawer->reset_picture_colors();
}
void tell_player_of_transition(float) {}
bool transition_camera_is_there() {
    static const StringId kAnimated("ANIMATED");
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera && camera->first() && camera->first()->m_name == kAnimated;
}
void tell_player_mode_changed(const String& previous, const String& next) {
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    for (CComponent* const each : player->parts) each->mode_changed(previous, next);
}
void choose_mode_sounds(int32_t number) {
    if (g_music) g_music->states().set_mode(sound::MusicMode(number));
}
bool menus_pause_game() { return g_menus && g_menus->pauses_game(); }
void skip_cutscene() { g_cutscenes.ask_to_skip(); }
void call_59CD00() {}
void set_menu_blur(float) {}
void tell_renderer_of_menu(bool) {}
void call_449AE0() {}
bool time_is_displaced() {
    static const StringId kPart("PHASEDISPLACEMENT");
    const CEntity* const player = g_time_speed != 1.0f ? game_entities().m_player.get() : nullptr;
    return player && player->part(kPart);
}
void show_displaced_time(bool shown) { show_drift(shown); }
void close_debug_menu() {}
void tell_renderer_speed_is_kept() {
    if (g_frame_drawing) g_frame_drawing->m_speed = 1;
}
void call_39AEC4() {}
void hold_surroundings(bool on) {
    if (g_sounds) g_sounds->streams().hold_group(sound::kSurroundings, on);
}
// Left out: who is told of the slots (0x00271AC4).
void read_profile() {
    g_game->m_saved_board.set_file(String("game"), String(".bmssv"));
    g_game->m_profile_board.set_file(String("pkprfl"), String(".bmssv"));
    saving().finish();
    saving().tell();
}
// The original's thread looks into every folder of the save (0x003FA2D4, 0x003F9C1C) and hands on what it found (0x00116CB0, from 0x00117154 on).
void read_save_summaries() {
    auto* const mode = static_cast<MainMenuMode*>(g_game->find_mode(String("MAINMENU")));
    if (!mode) return;
    saving().finish();
    saving().tell();
    for (uint32_t i = 0; i < 3; ++i) {
        FileSummary& file = mode->m_files[i];
        file = {};
        Blackboard profile, save;
        const Saving::Found found = saving().look_into(String(("profile" + std::to_string(i)).c_str()), profile, save);
        file.m_is_there = found == Saving::Found::kWhole && summarize(profile, save, file);
        file.m_is_damaged = found == Saving::Found::kDamaged;
    }
    mode->m_files_are_read = true;   // @ 0x00133BCC
}
void make_main_camera() { make_camera_entity(game_entities(), "MainCamera"); }
void show_minimap_board() {
    if (g_minimap) g_minimap->keep(g_game->m_board);
}

}  // namespace msr::game
