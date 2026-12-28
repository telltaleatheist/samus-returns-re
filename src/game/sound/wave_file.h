// A sound's or a piece of music's file (.bcwav, "CWAV"), as the game's nn::snd reads it. docs/audio.md, "The files".
#pragma once
#include <cstdint>
#include <vector>

#include "game/data/pack_files.h"
#include "platform/audio/mixer.h"

namespace msr::sound {

// Bytes from the first sample to that one. ADPCM: 8 for each 14 samples, and for a rest its header and codes.
uint32_t bytes_of_samples(audio::Format format, uint32_t samples);                  // 0x1C935C
// How many samples of each channel so many bytes hold.
uint32_t samples_of_bytes(audio::Format format, uint32_t bytes, uint32_t channels);   // 0x1ADEB0

struct WaveChannel {
    const uint8_t* samples = nullptr;   // 0x1C93F4
    // ADPCM alone (0x1E29BC):
    int16_t coefs[16] = {};
    audio::AdpcmContext start, loop;    // +0x20, +0x26: what comes before the first sample, and before the loop's first
};

class WaveFile {
 public:
    // FIX (A): the original takes the file as it is. Here one that leads outside itself, or whose format isn't one of the
    // three that the cartridge's files can have, isn't good, and has no channels.
    explicit WaveFile(data::Bytes bytes);
    bool good() const { return !channels.empty(); }

    audio::Format format = audio::Format::Pcm8;   // +0x00 of the file's INFO, behind its first 8 bytes (0x1C93D0)
    bool loops = false;                           // +0x01
    uint32_t rate = 0;                            // +0x04
    uint32_t loop_start = 0;                      // +0x08, in samples
    uint32_t end = 0;                             // +0x0C
    std::vector<WaveChannel> channels;            // +0x14: their number (0x1C93E0)
};

// What a voice plays of one channel, which must be there: from its first sample to its end, then, for a file that loops, from
// the loop's start to the end until the voice is stopped. Without `loop` it is played once.
std::vector<audio::WaveBuffer> wave_buffers(const WaveFile& file, size_t channel, bool loop);   // 0x1ADEF4
// Tells a voice of the channel's format, rate and ADPCM numbers. The channel must be there.
void ready_wave(audio::Mixer& mixer, int voice, const WaveFile& file, size_t channel);   // 0x1C9444
// Readies a voice for all of that, but doesn't start it. False: no such channel.
bool queue_wave(audio::Mixer& mixer, int voice, const WaveFile& file, size_t channel, bool loop);   // 0x1ADEF4

}  // namespace msr::sound
