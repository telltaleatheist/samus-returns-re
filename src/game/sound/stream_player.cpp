#include "game/sound/stream_player.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include "game/sound/sound_player.h"

namespace msr::sound {

using audio::BufferStatus;
using audio::State;

namespace {

constexpr uint32_t kBufferBytes = 0x4000;            // of each side: 0.88 seconds
constexpr float kSoon = 0.005f;                      // seconds or loudness: less than that is none

bool is_within(uint32_t groups, Group group) { return groups >> group & 1; }

}  // namespace

StreamPlayer::~StreamPlayer() {
    for (Stream& each : m_streams) end(each);
}

bool StreamPlayer::goes(const Stream& stream) const {
    return stream.begins || (stream.voices[0].voice >= 0 && m_mixer.state(stream.voices[0].voice) != State::Stop);
}

const StreamPlayer::Stream* StreamPlayer::find(const StringId& name) const {
    const auto found = std::ranges::find_if(m_streams, [&name](const Stream& each) {
        return (each.file && each.name == name) || std::ranges::any_of(each.asked, [&name](const Asked& asked) { return asked.what == Ask::kOpen && asked.name == name; });
    });
    return found == m_streams.end() ? nullptr : &*found;
}

// ---- asked for

// FIX (A): a file that isn't there stops the original for good; here it isn't begun. Nor is a damaged one, or one that isn't two sides of ADPCM: all on
// the cartridge are. The whole file is read at once, where the original's four threads read on as it plays.
std::shared_ptr<const StreamPlayer::File> StreamPlayer::open(const StringId& name) const {
    std::string_view stem = name.c_str();
    if (!m_files || !stem.ends_with(".wav")) return nullptr;
    stem.remove_suffix(4);
    file::FilePtr bytes;
    if (!m_files->open_file("rom:sounds/" + std::string(stem) + ".bcwav", &bytes)) return nullptr;
    WaveFile wave(bytes->bytes());
    if (!wave.good() || wave.format != audio::Format::Adpcm || wave.channels.size() < 2) return nullptr;
    return std::make_shared<const File>(File{std::move(bytes), std::move(wave)});
}

bool StreamPlayer::begin(Group group, const StringId& name, const StreamStart& how) {
    if (!*name.c_str()) return false;
    if (is_there(name)) {
        fade(name, how.fade_in, how.volume);
        return true;
    }
    const std::shared_ptr<const File> file = open(name);
    if (count(1u << group) < m_groups.streams_at_once(group) && start(group, name, file, how)) return true;
    return end_a_silent_one(group) && start(group, name, file, how);
}

bool StreamPlayer::start(Group group, const StringId& name, const std::shared_ptr<const File>& file, const StreamStart& how) {
    const auto free = std::ranges::find_if(m_streams, [this](const Stream& each) { return !goes(each); });   // 0x001ED254
    if (!file || free == m_streams.end()) return false;
    end(*free);
    Asked* const opened = ask(*free, Ask::kOpen);    // 0x001E9E00
    opened->file = file;
    opened->name = name;
    free->group = group;
    free->start = how.from;
    free->begins = true;                             // 0x001E9B6C
    Asked* const begun = ask(*free, Ask::kBegin);
    begun->repeats = how.repeats;
    begun->wait = how.wait;
    fade(*free, how.fade_in, how.volume, 0);
    if (is_within(m_held, group)) ask(*free, Ask::kPause);
    return true;
}

// The softest of those that are to be silent.
bool StreamPlayer::end_a_silent_one(Group group) {
    Stream* softest = nullptr;
    float volume = std::numeric_limits<float>::max();
    for (Stream& each : m_streams)
        if (goes(each) && each.group == group && each.file && each.to >= 0 && each.to < 0.05f && each.volume <= volume) softest = &each, volume = each.volume;
    if (softest) end(*softest);
    return softest != nullptr;
}

StreamPlayer::Asked* StreamPlayer::ask(Stream& stream, Ask what) {
    if (stream.asks >= int(stream.asked.size())) return nullptr;   // FIX (A): the original writes on behind the sixteenth
    Asked& asked = stream.asked[size_t(stream.asks++)];
    asked.what = what;
    return &asked;
}

uint32_t StreamPlayer::count(uint32_t groups) const {
    return uint32_t(std::ranges::count_if(m_streams, [&](const Stream& each) { return goes(each) && is_within(groups, each.group); }));
}

int32_t StreamPlayer::sample_of(const StringId& name) const {
    const Stream* const stream = find(name);         // 0x00213E88
    return stream ? int32_t((stream->read + 13) / 14 * 14) : 0;
}

void StreamPlayer::stop(const StringId& name) {
    if (Stream* const stream = find(name)) end(*stream);
}

void StreamPlayer::fade(const StringId& name, float seconds, float volume) {
    if (Stream* const stream = find(name)) fade(*stream, seconds, volume, 0);
}

void StreamPlayer::fade_groups(uint32_t groups, float seconds, float volume, bool of_its_own) {
    for (Stream& each : m_streams)
        if (goes(each) && is_within(groups, each.group)) fade(each, seconds, of_its_own ? each.to * volume : volume, 0);
}

void StreamPlayer::end_group(Group group, float seconds) {
    for (Stream& each : m_streams) {
        if (!goes(each) || each.group != group) continue;
        if (!(seconds > 0)) end(each);
        else if (each.file) fade(each, seconds, 0, 0);   // one that isn't open yet goes on: it has no name to be found by
    }
}

void StreamPlayer::pause(const StringId& name) {
    if (Stream* const stream = find(name)) ask(*stream, Ask::kPause);
}

void StreamPlayer::pause_group(Group group) {
    for (Stream& each : m_streams)
        if (goes(each) && each.group == group) ask(each, Ask::kPause);
}

void StreamPlayer::go_on(Group group) {
    for (Stream& each : m_streams)
        if (goes(each) && each.group == group) ask(each, Ask::kGoOn);
}

void StreamPlayer::hold_group(Group group, bool held) {
    if (held) pause_group(group), m_held |= 1u << group;
    else go_on(group), m_held &= ~(1u << group);
}

void StreamPlayer::end(Stream& stream) {
    stream.begins = false;
    stream.asked.fill({});                           // 0x001F9960
    stream.asks = 0;
    for (size_t i = 0; i < m_states.size();) {       // 0x001F9C54
        if (!m_states[i].has_voices || &m_streams[m_states[i].stream] != &stream) {
            ++i;
            continue;
        }
        m_states[i] = m_states.back();
        m_states.pop_back();
    }
    for (HeardVoice& each : stream.voices) {         // 0x001E9F64
        if (each.voice >= 0) m_mixer.free_voice(each.voice);
        each = {};
    }
    stream.name = {};
    stream.file = nullptr;
}

// ---- the fade

// On the way already, it takes that share of the seconds which it was on the way.
void StreamPlayer::fade(Stream& stream, float seconds, float volume, float wait) {
    if (std::abs(stream.seconds - stream.time) < kSoon) {
        stream.wait = wait;
    } else {
        stream.wait = 0;
        seconds *= std::min(stream.time / stream.seconds, 1.0f);
    }
    stream.seconds = seconds;
    stream.to = volume;
    stream.from = stream.volume;
    stream.time = 0;
}

void StreamPlayer::step_fade(Stream& stream, float delta) {
    if (!goes(stream) || stream.begins) return;
    if (stream.wait > kSoon) {
        stream.wait -= delta;
    } else if (std::abs(stream.to - stream.volume) < kSoon) {
        stream.volume = stream.to;
        stream.time = stream.seconds = 0;
        if (stream.to < kSoon) end(stream);
    } else if (stream.seconds == 0) {
        stream.volume = stream.to;
    } else {
        stream.time += delta;
        const float way = stream.time / stream.seconds;
        stream.volume = way >= 1 ? stream.to : way < 0 ? stream.from : (1 - way) * stream.from + stream.to * way;
    }
}

// ---- the frame

// Left out: a flag that keeps a stream's fade back (+0x1CC1), which nothing was found to set, and one that closes them all (+0x1DCF, 0x0016CBF4): they are open
// from the start on, and the only caller, a level's loading, opens them.
void StreamPlayer::frame(float delta) {
    for (Stream& each : m_streams) {
        step_fade(each, delta);
        step_asked(each, delta);
        step_buffers(each);
    }
}

void StreamPlayer::step_asked(Stream& stream, float delta) {
    if (stream.asks <= 0) return;
    int left = 0;
    for (size_t i = 0; i < stream.asked.size(); ++i) {
        Asked& each = stream.asked[i];
        if (each.wait > delta) {
            each.wait -= delta;
            left = int(i) + 1;
            continue;
        }
        const Asked now = std::exchange(each, {});
        switch (now.what) {
            case Ask::kNothing: break;
            case Ask::kOpen:                         // 0x0059A350
                stream.file = now.file;
                stream.name = now.name;
                stream.given = stream.read = 0;
                break;
            case Ask::kBegin: begin_playing(stream, now.repeats); break;
            case Ask::kPause:
                for (HeardVoice& voice : stream.voices) set_voice_volume(m_mixer, voice, 0);
                set_state_later(stream, State::Pause);
                break;
            case Ask::kGoOn: set_state_later(stream, State::Play); break;
        }
    }
    stream.asks = left;
}

void StreamPlayer::begin_playing(Stream& stream, int32_t repeats) {
    if (!stream.begins) return;
    const WaveFile& wave = stream.file->wave;
    stream.playing = stream.giving = stream.reading = (stream.reading + 1) % kBuffers;
    stream.repeats = repeats;
    stream.volume = stream.from = 0;
    for (auto& side : stream.held) std::ranges::fill(side, 0);
    const int first = stream.reading;
    read(stream, true);
    read(stream, true);
    stream.begins = false;
    for (size_t side = 0; side < stream.voices.size(); ++side) {
        HeardVoice& voice = stream.voices[side];
        if (voice.voice >= 0) m_mixer.free_voice(voice.voice);
        voice = {.voice = m_mixer.alloc_voice(audio::kPriorityMax, nullptr, nullptr)};
        m_mixer.set_state(voice.voice, State::Pause);   // 0x001E2A0C: until the game's next step
        set_voice_volume(m_mixer, voice, 0);
        ready_wave(m_mixer, voice.voice, wave, side);
    }
    for (int i = 0; i < 2; ++i)
        for (size_t side = 0; side < stream.voices.size(); ++side)
            if (stream.held[side][(first + i) % kBuffers]) give(stream, side, (first + i) % kBuffers, i == 0);
    set_voice_sides(m_mixer, stream.voices[0], 0.99f, 0, false);   // 0x005989C4
    set_voice_sides(m_mixer, stream.voices[1], 0, 0.99f, false);
    if (const int32_t hertz = m_groups.muffling(stream.group); hertz < kUnfiltered)
        for (HeardVoice& voice : stream.voices) set_voice_filter(m_mixer, voice, hertz, true);
    set_state_later(stream, State::Play);
}

void StreamPlayer::give(Stream& stream, size_t side, int buffer, bool is_first) {
    const WaveFile& wave = stream.file->wave;
    const WaveChannel& channel = wave.channels[side];
    audio::WaveBuffer next;
    next.data = channel.samples + bytes_of_samples(wave.format, stream.first[buffer]);
    next.length = stream.held[side][buffer];
    next.id = uint32_t(buffer) + 1;
    // The two samples before the loop are given only as the count of all that the voice had is just the file's length: at most once, and never when that isn't
    // a multiple of 32, as read() leaves the rest out. Else the decoder goes on with the last two it had.
    const audio::AdpcmContext*& context = stream.context[side][buffer];
    context = is_first ? &channel.start : stream.given == wave.end ? &channel.loop : nullptr;
    next.has_context = context != nullptr;
    if (context) next.context = *context;
    m_mixer.append(stream.voices[side].voice, next);
    stream.held[side][buffer] |= kGiven;
    if (side + 1 < stream.voices.size()) return;
    stream.given += next.length;
    stream.giving = (stream.giving + 1) % kBuffers;
}

void StreamPlayer::step_buffers(Stream& stream) {
    const auto is_done = [&stream](size_t side) { return stream.status[side][stream.playing] == BufferStatus::Done; };
    const bool both_done = is_done(0) && is_done(1);
    bool reads = false;
    for (size_t side = 0; side < stream.voices.size(); ++side) {
        HeardVoice& voice = stream.voices[side];
        const bool is_last = side + 1 == stream.voices.size();
        if (voice.voice < 0) continue;
        if (m_mixer.state(voice.voice) != State::Play) {
            set_voice_volume(m_mixer, voice, 0);
            continue;
        }
        set_voice_volume(m_mixer, voice, m_groups.group_share(stream.group) * stream.volume);
        const int32_t hertz = m_groups.muffling(stream.group);
        set_voice_filter(m_mixer, voice, hertz, hertz < kUnfiltered);

        auto& held = stream.held[side];
        if (held[stream.giving] && !(held[stream.giving] & (kGiven | kPlayed | kAsked))) give(stream, side, stream.giving, false);
        const uint32_t next_read = held[stream.reading];
        if (is_last && !(next_read & kAsked) && (!next_read || next_read & kPlayed)) {
            for (auto& each : stream.held) each[stream.reading] |= kAsked;
            reads = true;
        }
        if (!both_done) continue;
        held[stream.playing] |= kPlayed;
        if (!is_last) continue;
        const int after = (stream.playing + 1) % kBuffers;
        if (!held[after]) {
            end(stream);
            return;
        }
        if (held[after] & kGiven && !(held[after] & kPlayed)) stream.playing = after;
    }
    if (reads) read(stream, false);
}

// FIX (A): of a start behind the file's end, as of one that goes on where it was, the original makes a buffer of fewer samples than none; here it is at its end.
void StreamPlayer::read(Stream& stream, bool begins) {
    if (!begins && !goes(stream)) return;
    const WaveFile& wave = stream.file->wave;
    if (!stream.read && stream.start) {
        const uint32_t from = stream.start < 0 ? wave.loop_start : uint32_t(stream.start);
        stream.read = std::min(from < wave.end ? (from + 13) / 14 * 14 : wave.end, wave.end);
        stream.start = 0;
    }
    uint32_t samples = samples_of_bytes(wave.format, kBufferBytes, 1);
    bool goes_back = false;
    if (const uint32_t rest = wave.end - stream.read; rest <= samples) {
        samples = rest;
        goes_back = stream.repeats != 0;
        if (stream.repeats > 0) --stream.repeats;
    }
    samples -= samples % 32;                         // so up to 31 before the end are never heard
    stream.first[stream.reading] = stream.read;
    for (auto& side : stream.held) side[stream.reading] = samples;
    stream.read = goes_back ? wave.loop_start : stream.read + samples;
    stream.reading = (stream.reading + 1) % kBuffers;
}

void StreamPlayer::heard(int voice, uint32_t buffer, BufferStatus status) {
    for (Stream& each : m_streams)
        for (size_t side = 0; side < each.voices.size(); ++side)
            if (each.voices[side].voice == voice && buffer - 1 < uint32_t(kBuffers)) each.status[side][buffer - 1] = status;
}

void StreamPlayer::set_state_later(Stream& stream, State state) { m_states.push_back({stream.voices[0].voice >= 0, size_t(&stream - m_streams.data()), state}); }

void StreamPlayer::set_states() {
    for (const NewState& each : m_states) {
        if (!each.has_voices) continue;
        for (HeardVoice& voice : m_streams[each.stream].voices) set_voice_state(m_mixer, voice, each.state);
    }
    m_states.clear();
}

}  // namespace msr::sound
