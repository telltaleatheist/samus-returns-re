#include "game/sound/wave_file.h"

#include <cstring>

namespace msr::sound {

namespace {

constexpr uint32_t kAdpcm = 0x300;   // what a channel's second place leads to, when it is DSP-ADPCM's numbers

template <class T> bool read(data::Bytes bytes, uint64_t at, T* out) {
    if (at > bytes.size() || sizeof *out > bytes.size() - at)
        return false;
    std::memcpy(out, bytes.data() + at, sizeof *out);
    return true;
}

bool read_context(data::Bytes bytes, uint64_t at, audio::AdpcmContext* out) {
    return read(bytes, at, &out->pred_scale) && read(bytes, at + 2, &out->y1) && read(bytes, at + 4, &out->y2);
}

bool read_channel(data::Bytes bytes, uint64_t info, uint64_t samples, uint32_t which, const WaveFile& file, WaveChannel* out) {
    uint32_t place, first, numbers;
    uint16_t kind;
    if (!read(bytes, info + 0x1C + 8 * uint64_t{which}, &place))
        return false;
    const uint64_t channel = info + 0x14 + place;
    if (!read(bytes, channel + 4, &first))
        return false;
    const uint64_t at = samples + 8 + first;
    // The last ADPCM byte counts when it holds one code, too.
    const uint64_t size = file.format == audio::Format::Adpcm ? uint64_t{file.end} / 14 * 8 + (file.end % 14 ? 1 + (file.end % 14 + 1) / 2 : 0)
                                                              : uint64_t{file.end} * (file.format == audio::Format::Pcm16 ? 2 : 1);
    if (at > bytes.size() || size > bytes.size() - at)
        return false;
    out->samples = bytes.data() + at;
    if (file.format != audio::Format::Adpcm)
        return true;
    return read(bytes, channel + 8, &kind) && kind == kAdpcm && read(bytes, channel + 0xC, &numbers) && read(bytes, channel + numbers, &out->coefs) &&
           read_context(bytes, channel + numbers + 0x20, &out->start) && read_context(bytes, channel + numbers + 0x26, &out->loop);
}

}  // namespace

uint32_t bytes_of_samples(audio::Format format, uint32_t samples) {
    if (format == audio::Format::Pcm8)
        return samples;
    if (format == audio::Format::Pcm16)
        return samples << 1;
    const uint32_t rest = samples % 14;
    return (samples / 14 * 16 + (rest ? rest + 2 : 0)) >> 1;
}

uint32_t samples_of_bytes(audio::Format format, uint32_t bytes, uint32_t channels) {
    if (format == audio::Format::Pcm8)
        return bytes / channels;
    if (format == audio::Format::Pcm16)
        return bytes / (channels << 1);
    const uint32_t codes = (bytes & 7) * 2;
    return (codes > 1 ? codes - 2 : 0) + (bytes >> 3) * 14;
}

WaveFile::WaveFile(data::Bytes bytes) {
    uint32_t info, samples, count;
    uint8_t how[2];
    if (bytes.size() < 4 || std::memcmp(bytes.data(), "CWAV", 4) != 0 || !read(bytes, 0x18, &info) || !read(bytes, 0x24, &samples))
        return;
    const uint64_t at = uint64_t{info} + 8;
    if (!read(bytes, at, &how) || !read(bytes, at + 4, &rate) || !read(bytes, at + 8, &loop_start) || !read(bytes, at + 0xC, &end) ||
        !read(bytes, at + 0x14, &count))
        return;
    if (how[0] > static_cast<uint8_t>(audio::Format::Adpcm) || count > bytes.size() / 8)
        return;
    format = static_cast<audio::Format>(how[0]);
    loops = how[1] != 0;
    // The mixer decodes ADPCM from the beginning of 14 samples; every loop on the cartridge begins at one.
    if (loops && (loop_start >= end || (format == audio::Format::Adpcm && loop_start % 14 != 0)))
        return;
    std::vector<WaveChannel> read_ones(count);
    for (uint32_t i = 0; i < count; ++i)
        if (!read_channel(bytes, at, samples, i, *this, &read_ones[i]))
            return;
    channels = std::move(read_ones);
}

std::vector<audio::WaveBuffer> wave_buffers(const WaveFile& file, size_t channel, bool loop) {
    const WaveChannel& from = file.channels[channel];
    audio::WaveBuffer whole;
    whole.data = from.samples;
    whole.length = file.end;
    whole.has_context = file.format == audio::Format::Adpcm;
    whole.context = from.start;
    if (!loop || !file.loops)
        return {whole};
    audio::WaveBuffer again = whole;
    again.data = from.samples + bytes_of_samples(file.format, file.loop_start);
    again.length = file.end - file.loop_start;
    again.loop = true;
    again.context = from.loop;
    return {whole, again};
}

void ready_wave(audio::Mixer& mixer, int voice, const WaveFile& file, size_t channel) {
    mixer.set_format(voice, file.format);
    mixer.set_rate(voice, static_cast<int32_t>(file.rate));
    if (file.format == audio::Format::Adpcm)
        mixer.set_adpcm_coefs(voice, file.channels[channel].coefs);
}

bool queue_wave(audio::Mixer& mixer, int voice, const WaveFile& file, size_t channel, bool loop) {
    if (channel >= file.channels.size())
        return false;
    ready_wave(mixer, voice, file, channel);
    for (const audio::WaveBuffer& buffer : wave_buffers(file, channel, loop))
        mixer.append(voice, buffer);
    return true;
}

}  // namespace msr::sound
