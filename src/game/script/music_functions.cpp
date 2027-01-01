// What scripts ask of the music.
#include <iterator>
#include <string_view>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/sound/sound_group.h"
#include "game/sound/sound_player.h"
#include "game/world/level_music.h"
#include "game/world/sound_there.h"
#include "game/world/surrounding_sounds.h"

namespace msr::script {

using namespace sound;

namespace {

// Without a name: all. One that isn't in the list is 0, which nothing has.
uint32_t importances_of(const char* name) {
    static constexpr const char* kNames[] = {nullptr, "NONE", "LOWEST", "ENVIRONMENT", "TRIGGER", "NORMAL", "EVENT", "STATE", "SCRIPT", "LOADING"};
    if (!name) return kAllMusic;
    for (uint32_t i = 1; i < std::size(kNames); ++i)
        if (std::string_view(name) == kNames[i]) return 1u << i;
    return 1;
}

int play(lua_State* L, uint32_t way) {
    const char* name = nullptr;
    bool resumes = true, crosses = true, is_never_held = false;
    int32_t importance = kScript;
    if (!read_arguments_from(L, 0, true, "s|bbbi", &name, &resumes, &crosses, &is_never_held, &importance)) return 0;
    game::play_music(name, uint32_t(importance), way | (resumes ? kResumes : kForgets) | (is_never_held ? kNeverHeld : 0), -1, -1, crosses ? 2 : 1);
    return 0;
}

}  // namespace

int play_music(lua_State* L) { return play(L, 0); }
int play_music_from_loop_start(lua_State* L) { return play(L, kFromLoop); }

int play_music_from_second(lua_State* L) {
    const char* name = nullptr;
    float second = 0;
    bool resumes = true, crosses = true, is_never_held = false;
    int32_t importance = kScript;
    if (!read_arguments_from(L, 0, true, "sf|bbbi", &name, &second, &resumes, &crosses, &is_never_held, &importance)) return 0;
    game::play_music(name, uint32_t(importance), (resumes ? kResumes : kForgets) | (is_never_held ? kNeverHeld : 0), -1, -1, crosses ? 2 : 1, crt::to_s32(second * 32728.0f));
    return 0;
}

int play_loading_music(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name)) game::play_music(name, kLoading, kClearsWaiting | kForgets, 1.1f, 0.5f, 1);
    return 0;
}

int play_custom_music(lua_State* L) {
    const char* name = nullptr;
    float fade_out = 0, fade_in = 0;
    int32_t change = 0;
    if (read_arguments(L, "sffi", &name, &fade_out, &fade_in, &change)) game::play_music(name, kScript, 0, fade_out, fade_in, uint32_t(change));
    return 0;
}

int play_stream(lua_State* L) {
    const char* file = nullptr;
    bool repeats = false;
    Piece piece;
    if (!read_arguments(L, "sbff", &file, &repeats, &piece.volume, &piece.fade_in)) return 0;
    piece.file = StringId(file);
    piece.repeats = repeats ? -1 : 0;
    piece.importance = kScript;
    if (game::g_music) game::g_music->play(0, piece, kResumes | kNeverHeld);
    return 0;
}

int play_loading_stream(lua_State* L) {
    const char* file = nullptr;
    int32_t place = 0;
    Piece piece;
    if (!read_arguments(L, "sif", &file, &place, &piece.volume)) return 0;
    piece.file = StringId(file);
    piece.repeats = -1;
    piece.importance = kLoading;
    piece.fade_in = 2;
    piece.change = 2;
    if (game::g_music) game::g_music->play(size_t(place), piece, kClearsWaiting | kForgets);
    return 0;
}

int stop_music(lua_State* L) {
    bool then_next = false;
    const char* name = nullptr;
    if (read_arguments_from(L, 0, true, "b|s", &then_next, &name)) game::stop_music(importances_of(name), then_next ? kStopClears : kThenNext);
    return 0;
}

// The original looks up which importance it is asked for, and then stops them all.
int stop_music_with_fade(lua_State* L) {
    float fade_out = -1;
    bool also_waiting = false;
    const char* name = nullptr;
    if (read_arguments(L, "f|bs", &fade_out, &also_waiting, &name)) game::stop_music(kAllMusic, also_waiting ? kStopClears | kNorWaiting : kThenNext, fade_out);
    return 0;
}

int stop_stream(lua_State*) {
    game::end_all_streams_of_music();
    return 0;
}

int fade_out_stream(lua_State* L) {
    float seconds = 0;
    if (read_arguments(L, "f", &seconds)) game::fade_all_streams_of_music(seconds);
    return 0;
}

int set_music_volume(lua_State* L) {
    float volume = 0;
    if (read_arguments(L, "f", &volume) && game::g_music) game::g_music->set_volume(volume);
    return 0;
}

int enable_music(lua_State* L) {
    bool on = false;
    if (read_arguments(L, "b", &on) && game::g_music) game::g_music->enable(on);
    return 0;
}

int is_music_enabled(lua_State* L) {
    lua_pushboolean(L, !game::g_music || game::g_music->is_enabled());
    return 1;
}

int is_music_playing(lua_State* L) {
    lua_pushboolean(L, game::music_is_heard());
    return 1;
}

int set_in_game_music_state(lua_State* L) {
    const char* name = nullptr;
    bool keeps = false;
    if (!read_arguments_from(L, 0, true, "s|b", &name, &keeps)) return 0;
    const std::string_view state(name);
    game::keep_music(false);
    game::ask_for_music(state == "RELAX" ? MusicState::kRelax : state == "DEATH" ? MusicState::kDeath : state == "COMBAT" ? MusicState::kCombat : MusicState::kNothing);
    game::keep_music(keeps);
    return 0;
}

// Its name is the original's. What it does is to tell the music which kind of boss is fought.
int set_camera_enemy(lua_State* L) {
    const char* kind = nullptr;
    if (read_arguments(L, "s", &kind)) game::set_fought_kind(StringId(kind));
    return 0;
}

int play_current_environment_music(lua_State*) {
    game::end_music_stream();
    return 0;
}

// Left out: the same for the look.
int set_sub_area_environment_locked(lua_State* L) {
    bool look = false, sounds = false, music = false;
    if (!read_arguments(L, "bbb", &look, &sounds, &music)) return 0;
    game::hold_surrounding_sounds(sounds);
    game::hold_level_music(music);
    return 0;
}

int play_current_environment_sound(lua_State*) {
    game::begin_surrounding_sound_again();
    return 0;
}

int stop_environment_sound(lua_State*) {
    game::end_surrounding_sound(false);
    return 0;
}

int enable_environment_sounds(lua_State* L) {
    bool on = false;
    if (read_arguments(L, "b", &on)) game::turn_surrounding_sounds(on);
    return 0;
}

int is_environment_sound_enabled(lua_State* L) {
    lua_pushboolean(L, game::g_surrounding_sounds.is_on);
    return 1;
}

int pause_environment(lua_State* L) {
    bool paused = false;
    if (read_arguments(L, "b", &paused)) game::pause_surrounding_sounds(paused);
    return 0;
}

int set_environment_volume(lua_State* L) {
    float volume = 0;
    if (read_arguments(L, "f", &volume)) game::set_surrounding_volume(volume);
    return 0;
}

// Left out: the menus are told (0x00449BE8).
int set_loading_screen(lua_State* L) {
    bool shown = false;
    if (read_arguments(L, "b", &shown)) game::show_loading_screen(shown);
    return 0;
}

int set_effects_silent(lua_State* L) {
    bool silent = true;
    if (read_arguments(L, "b", &silent) && game::g_sounds) game::g_sounds->silence_groups(1u << sound::kEffects, silent);
    return 0;
}

}  // namespace msr::script
