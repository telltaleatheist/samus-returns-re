#include "game/world/surrounding_sounds.h"

#include <algorithm>

#include "game/data/file_reader.h"
#include "game/sound/game_sounds.h"
#include "game/sound/sound_player.h"

namespace msr::game {

SurroundingSounds g_surrounding_sounds;

namespace {

sound::StreamPlayer* streams() { return g_sounds ? &g_sounds->streams() : nullptr; }
void silence(float seconds) {
    if (streams()) streams()->fade_groups(1u << sound::kSurroundings, seconds, 0);
}

// @ 0x001BCE38
void begin(const StringId& file, const HowHeard& how) {
    if (!g_surrounding_sounds.is_on || !*file.c_str() || !streams()) return;
    streams()->begin(sound::kSurroundings, file, {.repeats = -1, .volume = how.m_volume, .fade_in = how.m_fade_in, .wait = how.m_wait});
}

// Left out: its reverb (0x001B1A58, 0x001CFED0). @ 0x00186C64
void change_to(const SurroundingSound* its) {
    SurroundingSounds& of = g_surrounding_sounds;
    if (!its) {
        end_surrounding_sound(false);
    } else if (of.now && of.now->m_file == its->m_file) {
        if (streams()) streams()->fade(its->m_file, its->m_how.m_fade_in, its->m_how.m_volume);
    } else {
        end_surrounding_sound(false);
        const HowHeard* how = &its->m_how;
        if (of.now)
            if (const auto after = std::ranges::find(its->m_after, of.now->m_name, &SurroundingSound::After::m_name); after != its->m_after.end()) how = &after->m_how;
        begin(its->m_file, *how);
    }
    of.now = its;
}

HowHeard read_how(data::FileReader& from) {
    HowHeard how;
    how.m_fade_in = from.take<float>(), how.m_fade_out = from.take<float>(), how.m_wait = from.take<float>(), how.m_volume = from.take<float>();
    how.m_reverb = from.take<int32_t>();
    return how;
}

}  // namespace

void forget_surrounding_sounds() {
    silence(1);
    const bool is_on = g_surrounding_sounds.is_on;
    g_surrounding_sounds = {};
    g_surrounding_sounds.is_on = is_on;
}

bool read_surrounding_sounds(data::Bytes file) {
    auto& all = g_surrounding_sounds.all;
    data::FileReader from(file, 8);                  // "MSES" and a version, which it doesn't look at
    // FIX (A): the original makes room for any number, and reads on behind the file's end.
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        SurroundingSound& its = all.emplace_back();
        its.m_name = StringId(from.text());
        its.m_file = StringId(from.text());
        its.m_how = read_how(from);
        const auto others = from.take<int32_t>();
        for (int32_t k = 0; k < others && from.good(); ++k) {
            auto& after = its.m_after.emplace_back();
            after.m_name = StringId(from.text());
            HowHeard& how = after.m_how = read_how(from);
            const auto given = [](float& number, float otherwise) { if (number < 0) number = otherwise; };
            given(how.m_fade_in, its.m_how.m_fade_in), given(how.m_fade_out, its.m_how.m_fade_out);
            given(how.m_wait, its.m_how.m_wait), given(how.m_volume, its.m_how.m_volume);
            if (how.m_reverb < -1) how.m_reverb = its.m_how.m_reverb;
        }
    }
    if (!from.good()) all.clear();
    return from.good();
}

void choose_surrounding_sound(const StringId& name, bool again) {
    SurroundingSounds& of = g_surrounding_sounds;
    if (of.now && of.now->m_name == name && !again) return;
    const auto found = std::ranges::find(of.all, name, &SurroundingSound::m_name);
    const SurroundingSound* const its = found == of.all.end() ? nullptr : &*found;
    if (of.is_held) of.waits = its;
    else change_to(its);
}

void hold_surrounding_sounds(bool held) {
    SurroundingSounds& of = g_surrounding_sounds;
    if (of.is_held != held) {
        if (of.is_held && of.waits) change_to(of.waits);
        of.waits = nullptr;
    }
    of.is_held = held;
}

void drop_hold_of_surrounding_sounds() { g_surrounding_sounds.is_held = false, g_surrounding_sounds.waits = nullptr; }

void begin_surrounding_sound_again() {
    if (const SurroundingSound* const its = g_surrounding_sounds.now) begin(its->m_file, its->m_how);
    else silence(3);
}

void end_surrounding_sound(bool at_once) {
    const SurroundingSound* const its = g_surrounding_sounds.now;
    if (!its) return silence(at_once ? 0 : 3.0f);
    if (!*its->m_file.c_str() || !streams()) return;
    if (at_once) streams()->stop(its->m_file);
    else streams()->fade(its->m_file, its->m_how.m_fade_out, 0);
}

void turn_surrounding_sounds(bool on) {
    SurroundingSounds& of = g_surrounding_sounds;
    if (of.is_on == on) return;
    of.is_on = on;
    if (!on) end_surrounding_sound(false);
    else if (of.now) begin(of.now->m_file, of.now->m_how);
}

void pause_surrounding_sounds(bool paused) {
    if (!streams()) return;
    if (paused) streams()->pause_group(sound::kSurroundings);
    else streams()->go_on(sound::kSurroundings);
}

void begin_surrounding_stream(const StringId& file, float volume, float fade_in, bool repeats) {
    if (streams() && *file.c_str()) streams()->begin(sound::kSurroundings, file, {.repeats = repeats ? -1 : 0, .volume = volume, .fade_in = fade_in});
}

void end_surrounding_streams(float seconds) {
    if (streams()) streams()->end_group(sound::kSurroundings, seconds);
}

void set_surrounding_volume(float volume) {
    if (streams()) streams()->fade_groups(1u << sound::kSurroundings, 0.25f, volume, true);
}

}  // namespace msr::game
