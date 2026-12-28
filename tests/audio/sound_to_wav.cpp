// One sound of the game as our mixer makes it, into a WAV file: nothing is played and no sound device is opened.
//   sound_to_wav effect|music SECONDS OUT.wav < IN.bcwav      (tools/sound_to_wav.py takes IN from the player's dump)
// "effect": one voice of the first channel, on every side alike, as 0x19C06C starts a sound that is the same everywhere.
// "music": the first two channels, one on each side in front, repeated for as long as asked, as 0x598F84 starts a stream.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "game/sound/wave_file.h"

using namespace msr;

int main(int count, char** given) {
    const bool music = count == 4 && std::strcmp(given[1], "music") == 0;
    if (count != 4 || (!music && std::strcmp(given[1], "effect") != 0))
        return std::fprintf(stderr, "sound_to_wav effect|music SECONDS OUT.wav < IN.bcwav\n"), 2;
    std::vector<uint8_t> bytes;
    uint8_t part[4096];
    while (const size_t size = std::fread(part, 1, sizeof part, stdin))
        bytes.insert(bytes.end(), part, part + size);
    const sound::WaveFile file(bytes);
    if (!file.good())
        return std::fprintf(stderr, "not a sound's file, or a damaged one\n"), 1;

    audio::Mixer mixer;
    mixer.set_master_volume(0.95f);   // the most that 0x59ACA8 gives
    const size_t voices = music && file.channels.size() > 1 ? 2 : 1;
    for (size_t i = 0; i < voices; ++i) {
        const int voice = mixer.alloc_voice(music ? audio::kPriorityMax : 0x80, nullptr, nullptr);
        constexpr float kLevel = 0.99f;   // 0x597990, 0x19C06C
        float gains[audio::kMixGains] = {kLevel, kLevel};
        if (voices == 2)
            gains[1 - i] = 0;
        else if (!music)
            gains[2] = gains[3] = kLevel;
        mixer.set_mix(voice, gains);
        mixer.set_volume(voice, music ? 1.0f : 0.6f);   // the most for each, from 0x1275C8: music is group 1, effects group 0
        sound::queue_wave(mixer, voice, file, i, music);
        mixer.set_state(voice, audio::State::Play);
    }
    std::vector<int16_t> out;
    int held = 0, highest = 0;
    for (double left = std::atof(given[2]) * audio::kDspRate; left > 0; left -= audio::kFramePairs) {
        int16_t frame[2 * audio::kFramePairs];
        mixer.mix_frame(frame);
        for (const int16_t v : frame) {
            highest = std::max(highest, std::abs(static_cast<int>(v)));
            held += v == 32767 || v == -32768;
        }
        out.insert(out.end(), frame, frame + 2 * audio::kFramePairs);
    }
    std::FILE* const to = std::fopen(given[3], "wb");
    if (!to)
        return std::fprintf(stderr, "can't write %s\n", given[3]), 1;
    const auto word = [to](uint32_t v, int size) { std::fwrite(&v, 1, size, to); };
    const uint32_t size = static_cast<uint32_t>(2 * out.size()), rate = static_cast<uint32_t>(std::lround(audio::kDspRate));
    std::fwrite("RIFF", 1, 4, to), word(36 + size, 4), std::fwrite("WAVEfmt ", 1, 8, to), word(16, 4);
    word(1, 2), word(2, 2), word(rate, 4), word(4 * rate, 4), word(4, 2), word(16, 2);
    std::fwrite("data", 1, 4, to), word(size, 4), std::fwrite(out.data(), 1, size, to);
    if (std::fclose(to) != 0)
        return 1;
    std::printf("%zu voices, %u Hz, %u samples, highest %d, %d held at the limit\n", voices, file.rate, file.end, highest, held);
}
