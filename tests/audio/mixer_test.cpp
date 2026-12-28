// The mixer, into a buffer: no sound device is opened. What is expected is worked out by hand from docs/audio.md's rules.
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "platform/audio/mixer.h"

using namespace msr::audio;

namespace {
int failed = 0;
void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++failed;
}

struct Frame {
    int16_t at[2 * kFramePairs];
    int left(int i) const { return at[2 * i]; }
    int right(int i) const { return at[2 * i + 1]; }
};
Frame mixed(Mixer& mixer) {
    Frame frame;
    mixer.mix_frame(frame.at);
    return frame;
}
bool is_silent(const Frame& frame) {
    for (const int16_t v : frame.at)
        if (v) return false;
    return true;
}

// A voice that plays those samples as they are.
int playing(Mixer& mixer, Format format, const void* data, uint32_t length, bool loop = false, uint32_t id = 1) {
    const int voice = mixer.alloc_voice(1, nullptr, nullptr);
    mixer.set_format(voice, format);
    mixer.set_interpolation(voice, Interp::None);
    WaveBuffer buffer;
    buffer.data = data, buffer.length = length, buffer.loop = loop, buffer.id = id;
    mixer.append(voice, buffer);
    mixer.set_state(voice, State::Play);
    return voice;
}

void note_event(void* user, int, uint32_t id, BufferStatus status) {
    *static_cast<std::string*>(user) += "WPD"[static_cast<int>(status)] + std::to_string(id) + " ";
}

void formats() {
    Mixer mixer;
    std::vector<int16_t> ramp(200);
    for (int i = 0; i < 200; ++i) ramp[i] = static_cast<int16_t>(i * 7 - 300);
    int voice = playing(mixer, Format::Pcm16, ramp.data(), 200);
    const Frame first = mixed(mixer), second = mixed(mixer);
    bool same = true;
    for (int i = 0; i < 160; ++i) same &= first.left(i) == ramp[i] && first.right(i) == ramp[i];
    for (int i = 0; i < 40; ++i) same &= second.left(i) == ramp[160 + i];
    check(same, "16-bit samples come out as they are, over two frames");
    check(second.left(40) == 0 && second.left(159) == 0 && is_silent(mixed(mixer)), "silence after the last");
    mixer.free_voice(voice);

    const int8_t bytes[] = {-128, 127, 1, 3};
    voice = playing(mixer, Format::Pcm8, bytes, 4);
    Frame frame = mixed(mixer);
    check(frame.left(0) == -32768 && frame.left(1) == 32512 && frame.left(2) == 256, "8-bit samples");
    mixer.free_voice(voice);
    voice = playing(mixer, Format::Pcm8, bytes, 2);
    mixer.set_channels(voice, 2);
    frame = mixed(mixer);
    check(frame.left(0) == -128 && frame.left(1) == 512 && frame.left(2) == 0, "a stereo voice is the average of each pair");
}

void adpcm() {
    const int16_t coefs[16] = {0, 0, 2048, 0};   // pair 1: the sample before it
    check(adpcm_sample(coefs, 0x03, 7, 0, 0) == 56 && adpcm_sample(coefs, 0x03, 8, 0, 0) == -64, "a code and its scale");
    check(adpcm_sample(coefs, 0x1C, 7, 28672, 0) == 32767 && adpcm_sample(coefs, 0x1C, 8, -32768, 0) == -32768, "held to 16 bits");
    check(adpcm_sample(coefs, 0x90, 1, 5, 0) == 6, "a predictor past the last pair");

    // Each sample one more than the one before, over two frames of 14; then the same again from its context.
    const uint8_t data[16] = {0x10, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x10, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    Mixer mixer;
    const int voice = mixer.alloc_voice(1, nullptr, nullptr);
    mixer.set_format(voice, Format::Adpcm);
    mixer.set_interpolation(voice, Interp::None);
    mixer.set_adpcm_coefs(voice, coefs);
    WaveBuffer buffer;
    buffer.data = data, buffer.length = 20, buffer.loop = true, buffer.has_context = true, buffer.context.y1 = 100;
    mixer.append(voice, buffer);
    mixer.set_state(voice, State::Play);
    const Frame frame = mixed(mixer);
    bool right = true;
    for (int i = 0; i < 160; ++i) right &= frame.left(i) == 101 + i % 20;
    check(right, "ADPCM over a frame's end, and every loop from its context");
    mixer.set_channels(voice, 2);
    check(mixed(mixer).left(159) == 0, "stereo ADPCM is silent");
}

void pitch() {
    int16_t ramp[300];
    for (int i = 0; i < 300; ++i) ramp[i] = static_cast<int16_t>(100 * i);
    Mixer mixer;
    int voice = playing(mixer, Format::Pcm16, ramp, 300);
    mixer.set_step(voice, 0.5);
    Frame frame = mixed(mixer);
    check(frame.left(1) == 0 && frame.left(2) == 100 && frame.left(3) == 100, "half the speed, no interpolation");
    mixer.set_interpolation(voice, Interp::Linear);
    frame = mixed(mixer);
    check(frame.left(0) == 8000 && frame.left(1) == 8050 && frame.left(2) == 8100, "linear");
    mixer.set_interpolation(voice, Interp::Polyphase);
    frame = mixed(mixer);
    check(frame.left(0) == 16000 && frame.left(1) == 16050, "the cubic keeps a straight line");
    mixer.free_voice(voice);
    const int16_t peak[] = {0, 0, 1600, 0, 0, 0};
    voice = playing(mixer, Format::Pcm16, peak, 6);
    mixer.set_interpolation(voice, Interp::Polyphase);
    mixer.set_step(voice, 0.5);
    frame = mixed(mixer);
    check(frame.left(1) == -100 && frame.left(3) == 900 && frame.left(4) == 1600 && frame.left(5) == 900 && frame.left(7) == -100, "the cubic round a peak");
    mixer.free_voice(voice);

    voice = playing(mixer, Format::Pcm16, ramp, 300);
    mixer.set_step(voice, 3);
    check(mixed(mixer).left(5) == 1500, "three times the speed");
    mixer.set_rate(voice, 32728);
    check(mixer.step(voice) == 1, "music's rate goes sample by sample");
    mixer.set_rate(voice, 16000);
    mixer.set_pitch(voice, 2);
    check(std::fabs(mixer.step(voice) - 2 * 16000 / 32728.0) < 1e-7, "a rate and a pitch");
    mixer.set_pitch(voice, std::numeric_limits<float>::quiet_NaN());
    check(mixer.step(voice) == 0, "a pitch that is no number");
    mixer.set_rate(voice, -5);
    mixer.set_pitch(voice, 1);
    check(mixer.step(voice) == 0, "a rate below 0");
    mixer.set_step(voice, 1e9);
    check(mixer.step(voice) == kMaxStep, "the fastest");
}

void queue() {
    Mixer mixer;
    std::string events;
    mixer.set_event_callback(note_event, &events);
    const int16_t ones[] = {1, 1, 1}, twos[] = {2, 2};
    const int voice = playing(mixer, Format::Pcm16, ones, 3, false, 1);
    WaveBuffer next;
    next.data = twos, next.length = 2, next.id = 2;
    mixer.append(voice, next);
    Frame frame = mixed(mixer);
    check(frame.left(2) == 1 && frame.left(3) == 2 && frame.left(4) == 2 && frame.left(5) == 0, "one buffer right after another");
    check(events == "W1 W2 P1 D1 P2 D2 ", "their events");
    check(!mixer.busy(voice) && mixer.state(voice) == State::Play, "ran dry, and still on");
    next.id = 3;
    mixer.append(voice, next);
    check(mixed(mixer).left(0) == 2, "a buffer after it ran dry");
    events.clear();
    next.length = 0, next.id = 4;
    check(mixer.append(voice, next) && events == "D4 ", "an empty buffer");
    mixer.set_state(voice, State::Stop);
    next.length = 2;
    for (int i = 0; i < kQueueMax; ++i) mixer.append(voice, next);
    events.clear();
    next.id = 5;
    check(!mixer.append(voice, next) && events == "D5 ", "a full queue");
    mixer.free_voice(voice);
    check(events.size() == 3 + 3 * kQueueMax && !mixer.allocated(voice), "all are done when the voice goes");

    int16_t count[200];
    for (int i = 0; i < 200; ++i) count[i] = static_cast<int16_t>(i + 1);
    const int other = playing(mixer, Format::Pcm16, count, 200, true, 9);
    mixed(mixer);
    check(mixer.play_position(other) == 160 && mixer.play_buffer(other) == 9, "where it is");
    mixer.set_state(other, State::Pause);
    check(is_silent(mixed(mixer)) && mixer.play_position(other) == 160, "a pause keeps the place");
    mixer.set_state(other, State::Play);
    frame = mixed(mixer);
    check(frame.left(0) == 161 && frame.left(39) == 200 && frame.left(40) == 1, "a loop goes round");
    events.clear();
    mixer.set_state(other, State::Stop);
    check(events == "D9 " && mixer.play_position(other) == 0 && is_silent(mixed(mixer)), "a stop");
}

void filters() {
    const int16_t impulse[] = {8192, 0, 0, 0, 0, 0};
    Mixer mixer;
    int voice = playing(mixer, Format::Pcm16, impulse, 6);
    mixer.set_mono_filter(voice, true, 16384, 16384);
    Frame frame = mixed(mixer);
    check(frame.left(0) == 4096 && frame.left(1) == 2048 && frame.left(2) == 1024, "the one-pole filter");
    mixer.free_voice(voice);
    const int16_t each[5] = {16384, 8192, 4096, 8192, -4096};
    voice = playing(mixer, Format::Pcm16, impulse, 6);
    mixer.set_biquad(voice, true, each);
    frame = mixed(mixer);
    // 1; 1/2 + 1/2; 1/4 + 1/2 - 1/4; 1/4 - 1/4
    check(frame.left(0) == 8192 && frame.left(1) == 8192 && frame.left(2) == 4096 && frame.left(3) == 0, "the biquad, each coefficient");
    mixer.free_voice(voice);
    voice = playing(mixer, Format::Pcm16, impulse, 6);
    const int16_t delay[5] = {0, 16384, 0, 0, 0};
    mixer.set_mono_filter(voice, true, 16384, 0);
    mixer.set_biquad(voice, true, delay);
    frame = mixed(mixer);
    check(frame.left(0) == 0 && frame.left(1) == 4096 && frame.left(2) == 0, "one after the other");
}

void volumes() {
    const int16_t loud[] = {30000, -30000};
    Mixer mixer;
    const int voice = playing(mixer, Format::Pcm16, loud, 2, true);
    float gains[kMixGains] = {0.5f, 0, 0.25f, 1};
    mixer.set_mix(voice, gains);
    Frame frame = mixed(mixer);
    check(frame.left(0) == 22500 && frame.right(0) == 30000, "front and rear, left and right");
    mixer.set_volume(voice, 2);
    mixer.set_master_volume(0.5f);
    frame = mixed(mixer);
    check(frame.left(0) == 22500 && frame.right(1) == -30000, "a voice's volume and the whole");
    mixer.set_master_volume(1);
    frame = mixed(mixer);
    check(frame.left(0) == 32767 && frame.left(1) == -32768, "held to 16 bits");
    mixer.set_volume(voice, 3e38f);
    frame = mixed(mixer);
    check(frame.right(0) == 32767 && frame.right(1) == -32768, "past every number");
    gains[0] = 1, gains[2] = -1;   // more than any number, times nothing
    mixer.set_mix(voice, gains);
    check(mixed(mixer).left(0) == 0, "a sum that is no number is silence");
    mixer.set_soft_clipping(true);
    check(mixed(mixer).left(0) == 0, "also softly");
    mixer.set_volume(voice, 1);
    int last = 0;
    bool rises = true;
    for (const float gain : {0.7f, 0.77f, 0.9f, 1.0f, 1.5f, 2.0f, 4.0f}) {
        gains[0] = gain, gains[2] = 0;
        mixer.set_mix(voice, gains);
        frame = mixed(mixer);
        const int now = frame.left(0);
        if (gain < 0.765f) check(now == 21000, "what is well below the limit stays");
        rises = rises && now > last && now < 32767 && now <= int(30000 * gain) && frame.left(1) == -now;
        last = now;
    }
    check(rises, "louder is louder, below the limit, up and down alike");
    gains[0] = 3e38f;
    mixer.set_mix(voice, gains);
    frame = mixed(mixer);
    check(frame.left(0) == 32767 && frame.left(1) <= -32767, "past every number, softly");
    mixer.set_volume(voice, std::numeric_limits<float>::infinity());
    check(is_silent(mixed(mixer)), "a volume without an end is none");
    mixer.set_volume(voice, 1);
    mixer.set_master_volume(std::numeric_limits<float>::quiet_NaN());
    check(is_silent(mixed(mixer)) && mixer.master_volume() == 0, "a volume that is no number is none");
    mixer.set_volume(-1, 1);
    mixer.set_volume(kVoices, 1);
    check(!mixer.allocated(-1) && !mixer.allocated(kVoices), "voices that aren't there");
}

struct Heard {
    int calls = 0;
    int32_t first[2][4] = {};
};
void hear(void* user, int bus, int32_t* channels[4], int) {
    Heard& heard = *static_cast<Heard*>(user);
    ++heard.calls;
    for (int i = 0; i < 4; ++i) heard.first[bus][i] = channels[i][0];
}
void swap_sides(void*, int, int32_t* channels[4], int samples) {
    for (int i = 0; i < samples; ++i) std::swap(channels[0][i], channels[1][i]);
}

void buses() {
    const int16_t steady[] = {1000};
    Mixer mixer;
    const int voice = playing(mixer, Format::Pcm16, steady, 1, true);
    const float gains[kMixGains] = {0, 0, 0, 0, 0.1f, 0.2f, 0.3f, 0.4f, 1, 0, 0, 2};
    mixer.set_mix(voice, gains);
    check(!mixer.aux_active(0) && is_silent(mixed(mixer)), "a bus with nothing on it carries no sound");
    Heard heard;
    mixer.set_aux_callback(0, hear, &heard);
    Frame frame = mixed(mixer);
    check(heard.calls == 1 && heard.first[0][0] == 100 && heard.first[0][1] == 200 && heard.first[0][2] == 300 && heard.first[0][3] == 400, "aux A's four channels");
    check(frame.left(0) == 400 && frame.right(0) == 600, "they come back to the main mix");
    mixer.set_aux_callback(1, hear, &heard);
    mixer.set_aux_return(0, 0);
    mixer.set_aux_return(1, 0.5f);
    frame = mixed(mixer);
    check(heard.calls == 3 && heard.first[1][0] == 1000 && heard.first[1][3] == 2000, "aux B's");
    check(frame.left(159) == 500 && frame.right(159) == 1000, "each at its own volume");
    mixer.set_aux_callback(1, swap_sides, nullptr);
    frame = mixed(mixer);
    check(frame.left(159) == 0 && frame.right(159) == 1500, "what the callback changes is heard");
    mixer.set_aux_callback(1, nullptr, nullptr);
    check(!mixer.aux_active(1) && is_silent(mixed(mixer)), "nothing on it any more");
    mixer.set_volume(voice, 1e30f);
    mixer.set_aux_return(0, 1);
    frame = mixed(mixer);
    check(frame.left(0) == 32767 && heard.first[0][0] == 1 << 30, "a bus past its limit");
    mixer.set_aux_callback(2, hear, &heard);
    mixer.set_aux_callback(-1, hear, &heard);
    check(!mixer.aux_active(2) && !mixer.aux_active(-1) && mixer.aux_return(2) == 0, "buses that aren't there");
}

void voices() {
    Mixer mixer;
    std::string events;
    mixer.set_event_callback(note_event, &events);
    const DropCallback dropped = [](void* user, int voice) { *static_cast<std::string*>(user) += "dropped" + std::to_string(voice) + " "; };
    check(mixer.alloc_voice(-1, nullptr, nullptr) == -1 && mixer.alloc_voice(kPriorityMax + 1, nullptr, nullptr) == -1, "priorities there aren't");
    for (int i = 0; i < kVoices; ++i)
        check(mixer.alloc_voice(i == 3 || i == 5 ? 10 : 20, dropped, &events) == i, "24 voices");
    check(mixer.alloc_voice(9, nullptr, nullptr) == -1 && events.empty(), "none for a lower priority");
    const int16_t one[] = {1};
    WaveBuffer buffer;
    buffer.data = one, buffer.length = 1, buffer.id = 7;
    mixer.append(3, buffer);
    events.clear();
    check(mixer.alloc_voice(10, dropped, &events) == 3 && events == "D7 dropped3 ", "the oldest of the lowest goes, its buffer done first");
    events.clear();
    check(mixer.alloc_voice(kPriorityMax, dropped, &events) == 5 && events == "dropped5 ", "then the next oldest");
    mixer.free_voice(8);
    events.clear();
    check(mixer.alloc_voice(0, nullptr, nullptr) == 8 && events.empty(), "a free one is taken first, and freeing drops nothing");

    Mixer full;
    for (int i = 0; i < kVoices; ++i) full.alloc_voice(kPriorityMax, nullptr, nullptr);
    check(full.alloc_voice(kPriorityMax, nullptr, nullptr) == -1, "the highest is never dropped");

    Mixer many;
    const int16_t some[] = {1000};
    for (int i = 0; i < kVoices; ++i) playing(many, Format::Pcm16, some, 1, true);
    check(mixed(many).left(80) == 24000 && many.frame_count() == 1, "24 at once");
}
}  // namespace

int main() {
    formats();
    adpcm();
    pitch();
    queue();
    filters();
    volumes();
    buses();
    voices();
    if (!failed) std::printf("mixer: ok\n");
    return failed != 0;
}
