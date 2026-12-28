// How much the game's step mixes, by a sound device made up for this: never more than what is wanted ahead, also after a long step; and that sound comes and
// goes in one frame where it would click. It also measures how long a step takes to mix 16 voices, all with ADPCM and a filter, and prints that.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "platform/audio/step_sound.h"

using namespace msr::audio;

namespace {
int failed = 0;
void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++failed;
}

struct MadeUp final : SoundDevice {
    uint32_t waiting() override { return queued; }
    void put(const int16_t* samples, uint32_t pairs) override {
        queued += pairs;
        heard.insert(heard.end(), samples, samples + 2 * pairs);
    }
    bool ran_dry() override { return std::exchange(dry, false); }
    void play(uint32_t pairs) {
        dry |= pairs > queued;
        queued -= std::min(pairs, queued);
    }
    // The largest change from one pair to the next, from there on.
    int steepest(size_t from) const {
        int most = from ? 0 : std::abs(int(heard[0]));
        for (size_t i = 2 * std::max<size_t>(from, 1); i < heard.size(); ++i) most = std::max(most, std::abs(heard[i] - heard[i - 2]));
        return most;
    }
    size_t pairs() const { return heard.size() / 2; }

    uint32_t queued = 0;
    bool dry = false;
    std::vector<int16_t> heard;
};

// A voice that holds one level: whatever changes in what is heard is the step's doing.
void plays_a_level(Mixer& mixer, std::vector<int16_t>& level) {
    level.assign(1000, 16000);
    const int voice = mixer.alloc_voice(1, nullptr, nullptr);
    mixer.set_format(voice, Format::Pcm16);
    WaveBuffer buffer;
    buffer.data = level.data(), buffer.length = uint32_t(level.size()), buffer.loop = true, buffer.id = 1;
    mixer.append(voice, buffer);
    mixer.set_state(voice, State::Play);
}

constexpr int kAheadMs = 70, kSteps = 30;
constexpr uint32_t kAhead = 2291, kStep = 1091;   // pairs in 70 ms and in a 30th of a second
constexpr int kGentle = 16000 / 160 + 1;

void a_device() {
    Mixer mixer;
    std::vector<int16_t> level;
    plays_a_level(mixer, level);
    MadeUp device;
    StepSound sound(mixer, &device, kAheadMs, kSteps);
    sound.step();
    check(device.queued >= kAhead && device.queued < kAhead + kFramePairs, "the first step mixes what is wanted ahead");
    check(device.steepest(0) <= kGentle, "the first sound comes gently");
    uint32_t least = ~0u, most = 0;
    for (int i = 0; i < 600; ++i) {
        device.play(kStep);
        least = std::min(least, device.queued);
        sound.step();
        most = std::max(most, device.queued);
    }
    check(least >= kAhead - kStep && !device.dry, "at 30 steps a second there is always enough");
    check(most < kAhead + kFramePairs, "and never more than that ahead");
    check(device.steepest(500) == 0, "and nothing comes or goes");

    const size_t before = device.pairs();
    device.play(kStep * 60);                        // two seconds in one step
    sound.step();
    check(device.pairs() - before < kAhead + kFramePairs, "after a long step nothing piles up");
    check(std::abs(int(device.heard[2 * before])) <= kGentle && device.steepest(before + 1) <= kGentle, "after the gap it comes gently");

    const size_t held = device.pairs();
    sound.hold();
    check(device.pairs() - held == kFramePairs && device.heard.back() == 0 && device.steepest(held) <= kGentle, "it goes gently as the game is held");
    sound.hold();
    check(device.pairs() - held == kFramePairs, "and nothing is mixed while it is held");
    device.play(kAhead * 2);
    const size_t again = device.pairs();
    sound.step();
    check(device.steepest(again) <= kGentle && device.heard.back() > 10000, "it comes gently as the game goes on");
}

// Every step of a slow computer lasts so many milliseconds longer. The device takes 512 of its samples at a time, 48,000 in a second.
bool runs_dry(double longer) {
    Mixer mixer;
    std::vector<int16_t> level;
    plays_a_level(mixer, level);
    MadeUp device;
    StepSound sound(mixer, &device, kAheadMs, kSteps);
    constexpr double kTakes = 512.0 / 48000 * 1000;
    sound.step();
    double now = 0, takes_at = 0, owed = 0;
    for (int i = 0; i < 3000; ++i) {
        for (now += 1000.0 / kSteps + longer; takes_at < now; takes_at += kTakes) {
            owed += kTakes * kDspRate / 1000;
            device.play(uint32_t(owed));
            owed -= uint32_t(owed);
        }
        if (device.dry) return true;
        sound.step();
    }
    return false;
}

void a_slow_computer() {
    int most = 0;
    while (most < 200 && !runs_dry(most + 1)) ++most;
    std::printf("each step may last %d ms longer\n", most);
    check(most >= 25, "a computer whose steps last 25 ms longer has enough");
}

void no_device() {
    Mixer mixer;
    StepSound sound(mixer, nullptr, kAheadMs, kSteps);
    uint32_t pairs = 0;
    on_mixed = [&](const int16_t*, uint32_t more) { pairs += more; };
    for (int i = 0; i < 3000; ++i) sound.step();
    on_mixed = nullptr;
    check(std::abs(int(pairs) - 3272850) <= int(kFramePairs), "without a device 3,000 steps mix 100 seconds");
}

void how_long() {
    Mixer mixer;
    std::vector<uint8_t> noise(8 * 4000);
    for (size_t i = 0; i < noise.size(); ++i) noise[i] = i % 8 ? uint8_t(i * 37) : 0x05;
    const int16_t coefs[16] = {1900, -900};
    for (int i = 0; i < 16; ++i) {
        const int voice = mixer.alloc_voice(1, nullptr, nullptr);
        mixer.set_format(voice, Format::Adpcm);
        mixer.set_adpcm_coefs(voice, coefs);
        mixer.set_pitch(voice, 1.1f);
        mixer.set_rate(voice, 32728);
        mixer.set_mono_filter(voice, true, 20000, 12000);
        WaveBuffer buffer;
        buffer.data = noise.data(), buffer.length = 14 * 4000, buffer.loop = true, buffer.id = 1;
        mixer.append(voice, buffer);
        mixer.set_state(voice, State::Play);
    }
    StepSound sound(mixer, nullptr, kAheadMs, kSteps);
    using Clock = std::chrono::steady_clock;
    double all = 0, longest = 0;
    constexpr int kMeasured = 1200;
    for (int i = 0; i < kMeasured; ++i) {
        const auto from = Clock::now();
        sound.step();
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - from).count();
        all += ms, longest = std::max(longest, ms);
    }
    std::printf("16 voices: %.3f ms a step, the longest %.3f ms\n", all / kMeasured, longest);
}
}  // namespace

int main() {
    a_device();
    a_slow_computer();
    no_device();
    how_long();
    std::printf("%d failed\n", failed);
    return failed != 0;
}
