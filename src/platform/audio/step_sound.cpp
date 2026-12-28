#include "platform/audio/step_sound.h"

#include <cmath>

namespace msr::audio {

StepSound::StepSound(Mixer& mixer, SoundDevice* device, int ahead_milliseconds, int steps_per_second)
    : m_mixer(mixer), m_device(device), m_ahead(uint32_t(std::lround(ahead_milliseconds * kDspRate / 1000))), m_step(kDspRate / steps_per_second) {}

void StepSound::step() {
    if (!m_device) {
        for (m_owed += m_step; m_owed >= kFramePairs; m_owed -= kFramePairs) mix(1);
        return;
    }
    if (m_device->ran_dry()) m_loudness = 0;
    for (uint32_t waiting = m_device->waiting(); waiting < m_ahead; waiting += kFramePairs) mix(1);
}

void StepSound::hold() {
    if (m_loudness > 0) mix(0);
}

void StepSound::mix(float to) {
    int16_t samples[2 * kFramePairs];
    if (before_frame) before_frame();
    m_mixer.mix_frame(samples);
    if (m_loudness != to)
        for (uint32_t i = 0; i < kFramePairs; ++i) {
            const float now = m_loudness + (to - m_loudness) * float(i + 1) / kFramePairs;
            for (int side = 0; side < 2; ++side) samples[2 * i + side] = int16_t(std::lround(float(samples[2 * i + side]) * now));
        }
    m_loudness = to;
    if (m_device) m_device->put(samples, kFramePairs);
    if (on_mixed) on_mixed(samples, kFramePairs);
}

}  // namespace msr::audio
