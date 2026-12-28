// Our sound files on what tests/audio/wave_files.py sends: "read", a length and as many bytes, or "count", how many samples of
// each format to turn into bytes and bytes into samples. No sound device is opened.
#include <cstdio>
#include <cstring>
#include <vector>

#include "game/sound/wave_file.h"
#include "platform/audio/adpcm.h"

using namespace msr;
using namespace msr::sound;

namespace {

bool take(void* to, size_t size) { return std::fread(to, 1, size, stdin) == size; }

void say_context(const audio::AdpcmContext& c) { std::printf(" %d,%d,%d", c.pred_scale, c.y1, c.y2); }

void say_buffers(const std::vector<uint8_t>& bytes, const WaveFile& file, size_t channel, bool loop) {
    std::printf(" plays");
    for (const audio::WaveBuffer& b : wave_buffers(file, channel, loop)) {
        std::printf(" %d+%u%s", static_cast<int>(static_cast<const uint8_t*>(b.data) - bytes.data()), b.length, b.loop ? "again" : "");
        if (b.has_context)
            say_context(b.context);
    }
}

// What our decoder has before the loop's first sample, and that place's header: the file says what they must be.
void say_loop(const WaveFile& file, const WaveChannel& channel) {
    int y1 = channel.start.y1, y2 = channel.start.y2;
    for (uint32_t i = 0; i < file.loop_start; ++i) {
        const uint8_t* const frame = channel.samples + i / 14 * 8;
        const uint8_t codes = frame[1 + i % 14 / 2];
        const int now = audio::adpcm_sample(channel.coefs, frame[0], i % 2 ? codes & 15 : codes >> 4, y1, y2);
        y2 = y1, y1 = now;
    }
    std::printf(" at-loop %d,%d,%d", channel.samples[file.loop_start / 14 * 8], y1, y2);
}

// The first channel as our mixer plays it, sample by sample.
void say_heard(const WaveFile& file) {
    audio::Mixer mixer;
    const int voice = mixer.alloc_voice(1, nullptr, nullptr);
    queue_wave(mixer, voice, file, 0, true);
    mixer.set_step(voice, 1);
    mixer.set_state(voice, audio::State::Play);
    std::printf("heard");
    for (int frame = 0; frame < 3; ++frame) {
        int16_t out[2 * audio::kFramePairs];
        mixer.mix_frame(out);
        for (uint32_t i = 0; i < audio::kFramePairs; ++i)
            std::printf(" %d", out[2 * i]);
    }
    std::printf("\n");
}

void read_one(bool short_one) {
    uint32_t size;
    if (!take(&size, sizeof size))
        return;
    std::vector<uint8_t> bytes(size);
    if (!take(bytes.data(), size))
        return;
    const WaveFile file(bytes);
    if (!file.good()) {
        std::printf("damaged\n");
        return;
    }
    std::printf("%d %d %u %u %u %zu\n", static_cast<int>(file.format), file.loops, file.rate, file.loop_start, file.end, file.channels.size());
    for (size_t i = 0; i < file.channels.size(); ++i) {
        const WaveChannel& channel = file.channels[i];
        std::printf("channel %d", static_cast<int>(channel.samples - bytes.data()));
        if (file.format == audio::Format::Adpcm)
            for (const int16_t c : channel.coefs)
                std::printf(" %d", c);
        say_buffers(bytes, file, i, false);
        say_buffers(bytes, file, i, true);
        if (!short_one && file.loops)
            say_loop(file, channel);
        std::printf("\n");
    }
    if (short_one)
        say_heard(file);
}

}  // namespace

int main() {
    char order;
    while (take(&order, 1)) {
        if (order == 'c') {
            uint32_t v[3];
            if (!take(v, sizeof v))
                return 1;
            const auto format = static_cast<audio::Format>(v[0]);
            std::printf("%u %u\n", bytes_of_samples(format, v[1]), samples_of_bytes(format, v[1], v[2]));
        } else {
            read_one(order == 's');
        }
        std::printf(".\n");
        std::fflush(stdout);
    }
}
