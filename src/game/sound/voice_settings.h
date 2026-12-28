// What one of the mixer's voices was last told, so that it is told only what is new. nn::snd's voice in the original.
#pragma once
#include <cstdint>

#include "platform/audio/mixer.h"

namespace msr::sound {

constexpr int32_t kUnfiltered = 16000;          // hertz: from here on the low-pass is off
bool differs(float a, float b);                 // by more than a voice is told of

struct HeardVoice {
    int voice = -1;                             // the mixer's
    float heard_volume = 1, heard_pitch = 1;    // +0x64, +0x1C
    float left = 0, right = 0;                  // +0x34 on
    bool filtered = false;                      // +0x07
    int16_t filter[2] = {0, 0};                 // +0x08: how much of what comes in, and of what went out before
};

void set_voice_state(audio::Mixer& mixer, HeardVoice& voice, audio::State state);   // 0x001BA110
void set_voice_volume(audio::Mixer& mixer, HeardVoice& voice, float volume);        // 0x001BA174
// The front, and the rear alike or not at all. 0x001BA1E8
void set_voice_sides(audio::Mixer& mixer, HeardVoice& voice, float left, float right, bool rear = true);
void set_voice_filter(audio::Mixer& mixer, HeardVoice& voice, int32_t hertz, bool on);   // 0x0059A758

}  // namespace msr::sound
