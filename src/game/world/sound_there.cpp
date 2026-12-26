#include "game/world/sound_there.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"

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
Vector3 g_ear{0, 0, 0};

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

void move_area_sound(uint32_t handle, const Vector3& to) {
    const auto found = std::ranges::find(g_area_loops, handle, &AreaSound::m_handle);
    if (found != g_area_loops.end()) found->m_at = to;
}

void end_area_sound(uint32_t handle, float fade_out) {
    const auto found = std::ranges::find(g_area_loops, handle, &AreaSound::m_handle);
    if (found != g_area_loops.end()) {
        note({*found, true, fade_out});
        g_area_loops.erase(found);
        return;
    }
    const auto its = [handle](const AreaSoundAsked& each) { return !each.m_sound.m_repeats && each.m_sound.m_handle == handle; };
    const auto once = std::ranges::find_if(g_area_sounds, its);
    const bool ended = std::ranges::any_of(g_area_sounds, [&its](const AreaSoundAsked& each) { return its(each) && each.m_ends; });
    if (once != g_area_sounds.end() && !ended) note({once->m_sound, true, fade_out});
}

void place_ear(const Vector3& camera, const Vector3& player, float share) {
    using crt::canonical;
    const float x = canonical(player.x - camera.x), y = canonical(player.y - camera.y), z = canonical(player.z - camera.z);
    const float distance = canonical(std::sqrt(x * x + y * y + z * z)), way = canonical(share * distance);
    const float one = canonical(1.0f / canonical(distance + 0x1.a36e2ep-14f));      // 0.0001 more, so that it is a number
    g_ear = {canonical(camera.x + x * one * way), canonical(camera.y + y * one * way), canonical(camera.z + z * one * way)};
}

}  // namespace msr::game
