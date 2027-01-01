// Which pieces of music the game's player of streams has open, for tests of a fight that runs in the game itself.
#pragma once
#include <cstdio>
#include <string>
#include <string_view>

#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"
#include "game/sound/stream_player.h"

struct msr::sound::StreamPlayerLook {
    // Their files' names without folder and ending, one behind the other; in brackets what fades to nothing.
    static std::string music(const StreamPlayer& of) {
        std::string all;
        for (const auto& stream : of.m_streams) {
            if (!of.goes(stream) || stream.group != kMusic) continue;
            const std::string_view path = stream.name.c_str();
            const std::string name(path.substr(path.rfind('/') + 1, path.rfind('.') - path.rfind('/') - 1));
            all += (all.empty() ? "" : " ") + (stream.to == 0 ? "(" + name + ")" : name);
        }
        return all;
    }
};

inline std::string music_now() { return msr::sound::StreamPlayerLook::music(msr::game::g_sounds->streams()); }
// It is open, and doesn't fade to nothing.
inline bool is_heard(const std::string& piece) { return (" " + music_now() + " ").find(" " + piece + " ") != std::string::npos; }

// Each change, with the step.
inline void tell_music() {
    static std::string before = "?";
    static unsigned steps = 0;
    if (const std::string now = music_now(); now != before) std::printf("  music, step %u: %s\n", steps, now.empty() ? "none" : now.c_str()), before = now;
    ++steps;
}
