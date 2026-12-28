// The long pieces, most of them music: four at once, each with two voices of the mixer, one for each side. docs/audio.md, "Streams".
// They are in the object of the voices (0x00156CA8), 0x59C bytes each from its +0x640 on.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/file/devices.h"
#include "game/sound/sound_group.h"
#include "game/sound/voice_settings.h"
#include "game/sound/wave_file.h"
#include "platform/audio/mixer.h"

namespace msr::sound {

class SoundPlayer;

struct StreamStart {
    int32_t repeats = 0;                        // +0x00: how often it goes back to its loop. -1: always
    // +0x04 not kept, 8 bytes: a loop of its own, which 0x00598F84 is given and doesn't look at
    float volume = 1;                           // +0x0C
    float fade_in = 0;                          // +0x10: seconds
    float wait = 0;                             // +0x14: seconds before it begins
    int32_t from = 0;                           // +0x18: the sample it begins at; below 0: where its loop begins
};

class StreamPlayer {
 public:
    StreamPlayer(audio::Mixer& mixer, const SoundPlayer& groups) : m_mixer(mixer), m_groups(groups) {}
    ~StreamPlayer();
    StreamPlayer(const StreamPlayer&) = delete;
    StreamPlayer& operator=(const StreamPlayer&) = delete;

    void take_files(const file::Registry* files) { m_files = files; }

    // One that is there already only goes to the new volume. False: no such file, or as many of its group as there may be and none of them silent. 0x001CF684
    bool begin(Group group, const StringId& name, const StreamStart& how);
    bool is_there(const StringId& name) const { return find(name) != nullptr; }   // from when it is asked for until it is over. 0x001B21C0
    uint32_t count(uint32_t groups) const;      // a bit for each group. 0x001D8DCC
    int32_t sample_of(const StringId& name) const;   // how far it was read, which is up to three seconds ahead of what is heard. 0x0020A534
    void stop(const StringId& name);            // at once. 0x001CFE54
    // To that volume in so many seconds. One that comes to 0 is over. 0x001B209C
    void fade(const StringId& name, float seconds, float volume);
    void fade_groups(uint32_t groups, float seconds, float volume, bool of_its_own = false);   // or to that share of the volume it has or goes to. 0x001CFFDC
    void end_group(Group group, float seconds);   // at once with no seconds. 0x0051CA14
    void pause(const StringId& name);           // 0x001E4958
    void pause_group(Group group);              // 0x0013B028
    void go_on(Group group);                    // 0x0051D434
    void hold_group(Group group, bool held);    // and so is what begins in it from then on. 0x0051D388

    void frame(float delta);                    // before each frame of the mixer's. 0x00597A60, behind its groups
    void set_states();                          // in the game's step: what began, pauses or goes on does so with it. 0x0059A1C0, 0x0059A7FC
    void heard(int voice, uint32_t buffer, audio::BufferStatus status);   // the mixer's word on one of its buffers

 private:
    friend struct StreamPlayerLook;             // the tests'
    static constexpr int kBuffers = 4;
    enum class Ask : uint8_t { kNothing = 0, kOpen = 1, kBegin = 2, kPause = 4, kGoOn = 5 };   // 3 is a stop, which nothing was found to ask for
    enum Held : uint32_t { kGiven = 0x80000000, kPlayed = 0x40000000, kAsked = 0x20000000 };   // the voice has it, had it, or it is to be read again

    struct File {
        file::FilePtr bytes;
        WaveFile wave;
    };
    struct Asked {                              // 0x3C bytes each at +0x1C8
        Ask what = Ask::kNothing;               // +0x00
        std::shared_ptr<const File> file;       // +0x04, +0x18: its name and where it is
        StringId name;
        int32_t repeats = 0;                    // +0x2C
        float wait = 0;                         // +0x38
    };
    struct Stream {
        std::shared_ptr<const File> file;       // +0x00, the first 0x400 bytes of it
        std::array<HeardVoice, 2> voices;       // +0x04
        audio::BufferStatus status[2][kBuffers] = {};   // +0x1D, +0x7D
        const audio::AdpcmContext* context[2][kBuffers] = {};   // +0x14, +0x74: what the decoder begins it with; null: it goes on
        uint32_t first[kBuffers] = {};          // which sample each buffer begins with: the original has a copy of 0x4000 bytes (+0xCC, +0xDC)
        StringId name;                          // +0x128
        int playing = 0, reading = 0, giving = 0;   // +0x150, +0x154, +0x158: which buffer
        uint32_t given = 0, read = 0;           // +0x15C, +0x160: samples
        uint32_t held[2][kBuffers] = {};        // +0x16C: how many samples each has, and Held
        float volume = 0, to = 1;               // +0x1A8, +0x1AC
        float time = 0, seconds = 0, from = 0, wait = 0;   // +0x1B0 to +0x1BC: of its fade
        int32_t repeats = 0;                    // +0x1C0
        std::array<Asked, 16> asked;            // +0x1C8
        int asks = 0;                           // +0x588
        Group group = kGroups;                  // +0x594
        int32_t start = 0;                      // +0x598
        bool begins = false;                    // its bit in the player's +0x1ED8: it is asked for
    };
    struct NewState {                           // 0x10 bytes each at the player's +0x1EA8
        bool has_voices = false;                // +0x00, +0x04: them. One that pauses before it has any isn't paused
        size_t stream = 0;                      // +0x0C
        audio::State state = audio::State::Play;   // +0x08
    };

    bool goes(const Stream& stream) const;      // 0x001ED1D4
    const Stream* find(const StringId& name) const;   // 0x001FE05C
    Stream* find(const StringId& name) { return const_cast<Stream*>(static_cast<const StreamPlayer*>(this)->find(name)); }
    std::shared_ptr<const File> open(const StringId& name) const;   // in 0x001CFBE4
    bool start(Group group, const StringId& name, const std::shared_ptr<const File>& file, const StreamStart& how);   // 0x001CFBE4
    bool end_a_silent_one(Group group);         // 0x001CF79C
    static Asked* ask(Stream& stream, Ask what);   // null: too many wait
    void end(Stream& stream);                   // 0x001E9C30
    static void fade(Stream& stream, float seconds, float volume, float wait);   // 0x001D7734
    void step_fade(Stream& stream, float delta);
    void step_asked(Stream& stream, float delta);
    void begin_playing(Stream& stream, int32_t repeats);   // 0x00598F84
    void give(Stream& stream, size_t side, int buffer, bool is_first);
    void step_buffers(Stream& stream);
    void read(Stream& stream, bool begins);     // 0x00599A90
    void set_state_later(Stream& stream, audio::State state);   // 0x0059A69C

    audio::Mixer& m_mixer;
    const SoundPlayer& m_groups;
    const file::Registry* m_files = nullptr;
    std::array<Stream, 4> m_streams;            // +0x640
    std::vector<NewState> m_states;             // +0x1EA8, and +0x1EC0 to where they go before they are set
    uint32_t m_held = 0;                        // +0x1F8C: a bit for each group
};

}  // namespace msr::sound
