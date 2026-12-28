#include "game/sound/voice_settings.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/math/vector2.h"

namespace msr::sound {

bool differs(float a, float b) {
    constexpr float kNearly = 1e-5f;
    return a < b - kNearly || b + kNearly < a;
}

void set_voice_state(audio::Mixer& mixer, HeardVoice& voice, audio::State state) {
    if (mixer.state(voice.voice) == state) return;
    if (state == audio::State::Stop) {
        voice.heard_volume = 0;
        mixer.set_volume(voice.voice, 0);
    }
    mixer.set_state(voice.voice, state);
}

void set_voice_volume(audio::Mixer& mixer, HeardVoice& voice, float volume) {
    if (!differs(volume, voice.heard_volume)) return;
    voice.heard_volume = volume;
    mixer.set_volume(voice.voice, volume);
}

// Left out: the reverb, on the first bus.
void set_voice_sides(audio::Mixer& mixer, HeardVoice& voice, float left, float right, bool rear) {
    voice.left = left, voice.right = right;
    const float gains[audio::kMixGains] = {left, right, rear ? left : 0, rear ? right : 0};
    mixer.set_mix(voice.voice, gains);
}

void set_voice_filter(audio::Mixer& mixer, HeardVoice& voice, int32_t hertz, bool on) {
    if (!on && !voice.filtered) return;
    voice.filtered = on;
    if (on) {                                        // 0x00428644
        float sine, cosine;
        table_sin_cos(float(uint32_t(hertz) & 0xFFFF) * 0.008f, sine, cosine);
        const float k = 2 - cosine, share = std::sqrt(k * k - 1) - k;
        voice.filter[0] = int16_t(crt::to_s32((share + 1) * 32768));
        voice.filter[1] = int16_t(-crt::to_s32(share * 32768));
    }
    mixer.set_mono_filter(voice.voice, on, voice.filter[0], voice.filter[1]);
}

}  // namespace msr::sound
