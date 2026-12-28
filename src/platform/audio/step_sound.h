// The mixer's sound, made in the game's own step and without a thread: each step mixes what a sound device needs to have a little ahead of what is
// heard, and no more, so a long step leaves a gap and nothing piles up. docs/audio.md, "Mixing in the step".
#pragma once
#include <cstdint>
#include <functional>

#include "platform/audio/mixer.h"

namespace msr::audio {

// What plays the samples. A pair is one for each side.
class SoundDevice {
 public:
    virtual ~SoundDevice() = default;
    virtual uint32_t waiting() = 0;                                 // pairs that it has and didn't play yet
    virtual void put(const int16_t* samples, uint32_t pairs) = 0;
    virtual bool ran_dry() = 0;                                     // since it was asked before
};

class StepSound {
 public:
    // Without a device it mixes as much as a step lasts, and nobody hears it: sounds still come to their end.
    StepSound(Mixer& mixer, SoundDevice* device, int ahead_milliseconds, int steps_per_second);

    void step();   // once in each step of the game
    void hold();   // the game stands still: the sound goes in one frame, and nothing is mixed until the next step

    std::function<void()> before_frame;   // each that is mixed

 private:
    void mix(float to);   // one frame, on its way to that loudness

    Mixer& m_mixer;
    SoundDevice* m_device;
    uint32_t m_ahead;       // pairs
    double m_step;          // pairs that last as long as a step
    double m_owed = 0;      // pairs, without a device
    float m_loudness = 0;   // 0 to 1: as sound begins again it comes in one frame, so that it doesn't click
};

inline std::function<void(const int16_t* samples, uint32_t pairs)> on_mixed;   // for tests: all that is mixed

}  // namespace msr::audio
