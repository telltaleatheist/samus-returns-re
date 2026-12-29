#include "game/sound/game_music.h"

#include <utility>

#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"

namespace msr::game {

sound::MusicKeeper* g_music = nullptr;

void play_music(const char* name, uint32_t importance, uint32_t way, float fade_out, float fade_in, uint32_t change, int32_t from) {
    if (g_music) g_music->play(StringId(name), importance, way, fade_out, fade_in, change, from);
}

void play_music_file(size_t place, sound::Piece piece, uint32_t way) {
    if (!g_music) return;
    piece.volume = g_music->volume_of(piece.file);
    g_music->play(place, piece, way);
}

void play_effect_stream(const char* file) {
    if (g_sounds) g_sounds->streams().begin(sound::kEffects, StringId(file), {.volume = g_music ? g_music->volume_of(StringId(file)) : 1.0f});
}

void stop_music(uint32_t importances, uint32_t how, float fade_out) {
    if (g_music) g_music->stop(importances, how, fade_out);
}

bool music_is_heard() { return g_sounds && g_sounds->streams().count(1u << sound::kMusic); }

void end_all_streams_of_music() {
    if (g_sounds) g_sounds->streams().end_group(sound::kMusic, -1);
}

void fade_all_streams_of_music(float seconds) {
    if (g_sounds) g_sounds->streams().fade_groups(1u << sound::kMusic, seconds, 0);
}

void end_music_of_play() {
    silence_effects();
    ask_for_music(sound::MusicState::kRelax, true);
    stop_music(sound::kAllMusic, sound::kThenNext | sound::kStopClears | sound::kNorWaiting, 0.5f);
    if (g_sounds) g_sounds->streams().end_group(sound::kSurroundings, 0);
}

void begin_music_of_her_end() {
    const float fade = CTunablePlayerLifeComponent::s_tunable.on_death_musics_fade;
    stop_music(sound::kAllMusic, sound::kThenNext | sound::kStopClears | sound::kNorWaiting, fade);
    if (g_sounds) g_sounds->streams().fade_groups(~0u, fade, 0);
    ask_for_music(sound::MusicState::kRelax, true);
    play_music("death", sound::kScript, sound::kClearsWaiting | 8, 0, 0);
}

void ask_for_music(sound::MusicState state, bool always, float in) {
    if (g_music) g_music->states().ask(state, in, always);
}

void keep_music(bool kept) {
    if (g_music) g_music->states().m_is_kept = kept;
}

bool is_music_of(sound::MusicState state) { return g_music && g_music->states().state() == state; }

}  // namespace msr::game
