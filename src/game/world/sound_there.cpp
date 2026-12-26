#include "game/world/sound_there.h"

#include <algorithm>
#include <utility>

namespace msr::game {
namespace {

void note(AreaSoundAsked what) {
    constexpr size_t kMost = 8;
    g_area_sounds.push_back(std::move(what));
    if (g_area_sounds.size() > kMost) g_area_sounds.pop_front();
}

}  // namespace

SoundThere g_sound_there;
AreaMusic g_area_music;
std::vector<AreaSound> g_area_loops;
std::deque<AreaSoundAsked> g_area_sounds;

void begin_area_music(const String& preset, MusicChange change) {
    if (*preset.c_str()) g_area_music = {preset, change};
}

void end_area_music() { g_area_music = {}; }

uint32_t begin_area_sound(AreaSound sound) {
    static uint32_t last = 0;
    if (++last == 0) ++last;
    sound.m_handle = last;
    note({sound, false, 0});
    if (sound.m_repeats) g_area_loops.push_back(std::move(sound));
    return last;
}

void end_area_sound(uint32_t handle, float fade_out) {
    const auto found = std::ranges::find(g_area_loops, handle, &AreaSound::m_handle);
    if (found == g_area_loops.end()) return;
    note({*found, true, fade_out});
    g_area_loops.erase(found);
}

}  // namespace msr::game
