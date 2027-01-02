// In the place of the game's music, for tests/script/music_functions.py: what it is told is said.
#include <bit>
#include <cstdio>

#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"
#include "game/world/drop_component.h"
#include "game/world/level_music.h"
#include "game/world/surrounding_sounds.h"

namespace {
unsigned bits(float value) { return value == 0 ? 0 : std::bit_cast<uint32_t>(value); }
}  // namespace

namespace msr::sound {

float MusicKeeper::volume_of(const StringId&) const { return 0.75f; }

void MusicKeeper::play(size_t place, const Piece& piece, uint32_t way) {
    std::printf("piece %d %s repeats %d importance %u volume %x fades %x %x change %u follows %d way %x then %d\n", int(place), piece.file.c_str(), piece.repeats, piece.importance, bits(piece.volume), bits(piece.fade_out), bits(piece.fade_in), piece.change, piece.follows_volume, way, bool(piece.when_over));
}
bool MusicKeeper::play(const StringId&, uint32_t, uint32_t, float, float, uint32_t, int32_t) { return false; }
void MusicKeeper::stop(uint32_t, uint32_t, float) {}
void MusicKeeper::step(float) {}
void MusicKeeper::load(bool loads) { std::printf("loads %d\n", loads); }
bool MusicKeeper::plays(const StringId&, uint32_t) const { return false; }
void MusicKeeper::read(data::Bytes) {}
void MusicKeeper::set_volume(float volume) { std::printf("volume %x\n", bits(volume)); }
void MusicKeeper::enable(bool on) { std::printf("enable %d silent %d statue %d\n", on, game::g_sounds->is_silent(kEffects), game::drop_limits().m_first_statue_played); }

}  // namespace msr::sound

namespace msr::game {

static audio::Mixer mixer;
static sound::SoundPlayer player(mixer);
static sound::MusicKeeper keeper(player);
sound::MusicKeeper* g_music = &keeper;
[[maybe_unused]] static const bool is_there = (g_sounds = &player);

void play_music(const char* name, uint32_t importance, uint32_t way, float fade_out, float fade_in, uint32_t change, int32_t from) {
    std::printf("play %s importance %u way %x fades %x %x change %u from %d\n", name, importance, way, bits(fade_out), bits(fade_in), change, from);
}
void play_music_file(size_t place, sound::Piece piece, uint32_t way) {
    piece.volume = keeper.volume_of(piece.file);
    keeper.play(place, piece, way);
}
void stop_music(uint32_t importances, uint32_t how, float fade_out) { std::printf("stop %x how %x fade %x\n", importances, how, bits(fade_out)); }
void play_effect_stream(const char*) {}
bool music_is_heard() { return false; }
void end_all_streams_of_music() { std::printf("end streams 1 %x\n", bits(-1)); }
void fade_all_streams_of_music(float seconds) { std::printf("fade streams 1 %x 0 own 0\n", bits(seconds)); }
void end_music_of_play() {}
void begin_music_of_her_end() {}

static bool is_kept = false;
void keep_music(bool kept) { is_kept = kept; }
void ask_for_music(sound::MusicState state, bool always, float in) { std::printf("ask %d in %x always %d kept %d\n", int(state), bits(in), always, is_kept); }
bool is_music_of(sound::MusicState) { return false; }

// Of level_music.cpp.
LevelMusic g_level_music;
void forget_level_music() {}
bool read_level_music(data::Bytes) { return true; }
void choose_level_music(const StringId&, const StringId&, bool) {}
bool begin_level_music_again() { return std::printf("again \n"), true; }
void hold_level_music(bool held) { std::printf(" music %d\n", held); }
void drop_hold_of_level_music() {}
void end_music_before(const StringId&, const StringId&) {}
void fights_boss(const CEntity&) {}
void fights_nobody() {}
void set_fought_kind(const StringId& kind) { std::printf("fights %s kept %d\n", kind.c_str(), is_kept); }
sound::Fight fight_now() { return {}; }

// Of surrounding_sounds.cpp.
SurroundingSounds g_surrounding_sounds;
void forget_surrounding_sounds() {}
bool read_surrounding_sounds(data::Bytes) { return true; }
void choose_surrounding_sound(const StringId&, bool) {}
void hold_surrounding_sounds(bool held) { std::printf("holds sounds %d", held); }   // and then the music
void drop_hold_of_surrounding_sounds() {}
void begin_surrounding_sound_again() { std::printf("surroundings again \n"); }
void end_surrounding_sound(bool at_once) { std::printf("surroundings end %d\n", at_once); }
void turn_surrounding_sounds(bool on) { std::printf("surroundings on %d\n", on); }
void pause_surrounding_sounds(bool paused) { std::printf("%s 5\n", paused ? "pause" : "go on"); }
void begin_surrounding_stream(const StringId&, float, float, bool) {}
void end_surrounding_streams(float) {}
void set_surrounding_volume(float volume) { std::printf("fade streams 5 %x %x own 1\n", bits(0.25f), bits(volume)); }

}  // namespace msr::game
