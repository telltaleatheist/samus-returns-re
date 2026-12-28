// What the game asks of the music that goes with what goes on (music_states.h), for tests of who asks for it: with a keeper of its own, which no step is taken in.
#pragma once
#include <bit>
#include <cstdio>
#include <string>

#include "game/sound/game_music.h"
#include "game/sound/sound_player.h"

struct msr::sound::MusicStatesLook {
    // Play goes on, and that is what goes on in it.
    static void begin(MusicStates& of, MusicState state) {
        of.m_mode = MusicMode::kInGame, of.m_state = state;
        of.m_asked = MusicState::kNothing, of.m_is_kept = false;
    }
    static std::string asked(const MusicStates& of) {
        char text[64];
        std::snprintf(text, sizeof text, "%d %x %d", int(of.m_asked), of.m_asked == MusicState::kNothing ? 0 : std::bit_cast<uint32_t>(of.m_in), of.m_is_kept);
        return text;
    }
};

inline msr::sound::MusicStates& music_that_is_asked() {
    static msr::audio::Mixer mixer;
    static msr::sound::SoundPlayer player(mixer);
    static msr::sound::MusicKeeper keeper(player);
    msr::game::g_music = &keeper;
    return keeper.states();
}
