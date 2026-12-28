// The game's music, for all that asks for it. Without a player of it, in tests of single parts, nothing happens. docs/audio.md, "The music's keeper"
#pragma once
#include "game/sound/music_keeper.h"

namespace msr::game {

extern sound::MusicKeeper* g_music;             // at 0x0076F2C8

// By its name in the list of the pieces; see MusicKeeper::play.
void play_music(const char* name, uint32_t importance, uint32_t way, float fade_out = -1, float fade_in = -1, uint32_t change = 0, int32_t from = 0);
// By its file: no more than that and how it comes need be given, its volume is the list's.
void play_music_file(size_t place, sound::Piece piece, uint32_t way);
void stop_music(uint32_t importances, uint32_t how, float fade_out = -1);
bool music_is_heard();                          // 0x005E01AC
void end_all_streams_of_music();                // at once, whoever began them. 0x0051CA14 with 1
void fade_all_streams_of_music(float seconds);  // 0x001CFFCC with 1
// As play is left or begun again from the pause menu or after her death: in half a second, and what is around her at once. In 0x00451178, 0x004512BC, 0x00471570
void end_music_of_play();
// All that plays gives way to the music of her end, which is heard once. Left out: that a script can let it go on (0x002457A4), and what is going on (0x0057A988). In 0x0024F68C
void begin_music_of_her_end();

}  // namespace msr::game
