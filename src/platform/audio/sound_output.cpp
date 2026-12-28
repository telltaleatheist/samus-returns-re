#include "platform/audio/sound_output.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace msr::audio {
namespace {

constexpr int kPairBytes = 2 * sizeof(int16_t);

class Output final : public SoundDevice {
 public:
    explicit Output(std::string* why) {
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");   // what the device takes at a time, near 11 ms; SDL's own 1,024 would need more ahead
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            *why = SDL_GetError();
            return;
        }
        m_started = true;
        const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, int(std::lround(kDspRate))};
        m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, asks_for_more, this);
        if (!m_stream || !SDL_ResumeAudioStreamDevice(m_stream)) *why = SDL_GetError(), close();
    }
    ~Output() override {
        close();
        if (m_started) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    bool is_open() const { return m_stream != nullptr; }

    uint32_t waiting() override { return uint32_t(std::max(SDL_GetAudioStreamQueued(m_stream), 0) / kPairBytes); }

    void put(const int16_t* samples, uint32_t pairs) override {
        if (!pairs) return;
        SDL_LockAudioStream(m_stream);
        SDL_PutAudioStreamData(m_stream, samples, int(pairs) * kPairBytes);
        std::copy_n(samples + 2 * (pairs - 1), 2, m_last);
        SDL_UnlockAudioStream(m_stream);
    }

    bool ran_dry() override {
        SDL_LockAudioStream(m_stream);
        const bool dry = std::exchange(m_dry, false);
        SDL_UnlockAudioStream(m_stream);
        return dry;
    }

 private:
    // On SDL's thread, with the stream locked, before the device takes what is there. When that is too little, the last sample goes down to silence
    // in one frame, where it would break off with a click.
    static void SDLCALL asks_for_more(void* user, SDL_AudioStream* stream, int more, int) {
        auto& its = *static_cast<Output*>(user);
        if (more <= 0) return;
        its.m_dry = true;
        if (!its.m_last[0] && !its.m_last[1]) return;
        int16_t fade[2 * kFramePairs];
        for (int i = 0; i < int(std::size(fade)); ++i) fade[i] = int16_t(its.m_last[i % 2] * (int(kFramePairs) - 1 - i / 2) / int(kFramePairs));
        its.m_last[0] = its.m_last[1] = 0;
        SDL_PutAudioStreamData(stream, fade, sizeof fade);
    }
    void close() {
        if (m_stream) SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
    }

    SDL_AudioStream* m_stream = nullptr;
    bool m_started = false;
    int16_t m_last[2] = {0, 0};   // the last pair that was put. This and the next are SDL's thread's too
    bool m_dry = false;
};

}  // namespace

std::unique_ptr<SoundDevice> open_sound_device(std::string* why) {
    auto output = std::make_unique<Output>(why);
    if (!output->is_open()) return nullptr;
    return output;
}

}  // namespace msr::audio
