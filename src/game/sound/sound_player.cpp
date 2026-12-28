#include "game/sound/sound_player.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "game/data/file_reader.h"
#include "game/math/vector2.h"
#include "game/resource/resource_manager.h"

namespace msr::sound {

using audio::BufferStatus;
using crt::canonical;

struct SoundPlayer::Loaded {
    StringId name;
    resource::Resource* resource;
    WaveFile wave;
};

namespace {

constexpr float kNearly = 1e-5f;                     // what a voice is told of is only what differs by more
constexpr int32_t kUnfiltered = 16000;               // hertz: from here on the low-pass is off
constexpr int kVoicePriority = 0x80;

bool differs(float a, float b) { return a < b - kNearly || b + kNearly < a; }

// 0x001EC514: "sounds/", small letters, and .bcwav for .wav. FIX (A): for a name without .wav the original writes at no address; it is empty here.
std::string file_name(const char* name) {
    std::string path = std::string("sounds/") + name;
    const size_t end = path.find(".wav");
    if (!*name || end == std::string::npos) return {};
    path.resize(end);
    path += ".bcwav";
    for (char& c : path) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? char(c + ' ') : c;
    return path;
}

float length_of(const Vector3& v) { return canonical(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z)); }

// Not quite 1 long. In 0x001B2090
Vector3 unit(const Vector3& v) {
    const float length = length_of(v);
    if (!(length > 0)) return v;
    const float by = 1.0f / (length + 0.0001f);
    return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)};
}

}  // namespace

// ---- the limits

void SoundLimits::read(data::Bytes file) {
    data::FileReader from(file);
    from.skip(8);                                    // "CLSN" and a version, which it doesn't look at
    const auto most = from.take<uint32_t>(), count = from.take<uint32_t>();
    std::vector<Limit> limits;
    for (uint32_t i = 0; i < count && from.good(); ++i) {
        const uint32_t name = name_hash(from.text());
        limits.push_back({name, from.take<uint32_t>(), 0});
    }
    if (!from.good()) return;                        // FIX (A): the original reads on behind the file's end
    m_most = most;
    m_limits = std::move(limits);
}

bool SoundLimits::allows(uint32_t name) const {
    const auto found = std::ranges::find(m_limits, name, &Limit::name);
    return found == m_limits.end() ? m_most != 0 : found->now < found->most;
}

void SoundLimits::count(uint32_t name) {
    auto found = std::ranges::find(m_limits, name, &Limit::name);
    if (found == m_limits.end()) found = m_limits.insert(found, {name, m_most, 0});
    if (found->now < found->most) ++found->now;
}

void SoundLimits::uncount(uint32_t name) {
    const auto found = std::ranges::find(m_limits, name, &Limit::name);
    if (found != m_limits.end() && found->now) --found->now;
}

// ---- start and files

SoundPlayer::SoundPlayer(audio::Mixer& mixer) : m_mixer(mixer) {
    m_groups[kEffects].loudest = m_groups[3].loudest = 0.6f;
    m_groups[3].between = 10;
    m_mixer.set_event_callback([](void* user, int voice, uint32_t id, BufferStatus status) {
        for (Voice& each : static_cast<SoundPlayer*>(user)->m_voices)
            if (each.voice == voice && (id == 1 || id == 2)) each.status[id - 1] = status;
    }, this);
    for (Voice& each : m_voices) each.voice = m_mixer.alloc_voice(kVoicePriority, nullptr, nullptr);   // in 0x0059ACA8
    m_mixer.set_master_volume(0);
}

SoundPlayer::~SoundPlayer() {
    end_all(true, true);
    m_mixer.set_event_callback(nullptr, nullptr);
    for (const Voice& each : m_voices) m_mixer.free_voice(each.voice);
}

void SoundPlayer::start(data::Bytes limits) {
    m_limits.read(limits);
    m_muffled = 1u << kEffects | 1u << kSurroundings;
}

bool SoundPlayer::load(resource::ResourceManager& from, const StringId& file) {
    const std::string path = file_name(file.c_str());
    if (path.empty()) return false;
    resource::Resource* const resource = from.load(StringId(path.c_str()), resource::Group::Plain, resource::kSound);
    if (!resource) return false;
    m_resources = &from;
    const auto leaving = std::ranges::find(m_leaving, resource, &Loaded::resource);
    std::unique_ptr<Loaded> its;
    if (leaving != m_leaving.end()) {
        its = std::move(*leaving);
        m_leaving.erase(leaving);
    }
    if (std::ranges::find(m_files, file, &Loaded::name) != m_files.end()) return true;
    if (!its) its = std::make_unique<Loaded>(Loaded{file, resource, WaveFile(resource->bytes())});
    its->name = file;
    m_files.push_back(std::move(its));
    return true;
}

bool SoundPlayer::unload(const StringId& file) {
    const auto found = std::ranges::find(m_files, file, &Loaded::name);
    if (found == m_files.end()) return false;
    if ((*found)->resource->uses() >= 2) {
        m_resources->give_back((*found)->resource);
        return true;
    }
    std::unique_ptr<Loaded> its = std::move(*found);
    m_files.erase(found);
    // FIX (A): another name of the same file, which the original would still have, with nothing behind it. No name of the game's was seen to do that.
    std::erase_if(m_files, [&](const std::unique_ptr<Loaded>& each) { return each->resource == its->resource; });
    const bool is_heard = std::ranges::any_of(m_playing, [&](const Handle* each) { return each->sound->file == its.get(); });   // 0x0051D4F0
    if (is_heard) m_leaving.push_back(std::move(its));
    else m_resources->give_back(its->resource);
    return true;
}

void SoundPlayer::end_all(bool also_heard, bool and_files) {
    also_heard |= and_files;
    for (Handle& each : m_handles) {                 // 0x001513DC
        if (!each.used || (!also_heard && std::ranges::find(m_playing, &each) != m_playing.end())) continue;
        remove(*each.sound);
        free_handle(each);
    }
    if (also_heard) m_playing.clear();
    if (and_files) {
        for (const std::unique_ptr<Loaded>& each : m_files)
            for (int uses = each->resource->uses(); uses > 0; --uses) m_resources->give_back(each->resource);
        m_files.clear();
    }
    // FIX (A): the original also gives back a file that is still heard, and its voice would go on in memory that is free. It waits here for the next time.
    std::erase_if(m_leaving, [&](const std::unique_ptr<Loaded>& each) {
        if (std::ranges::any_of(m_sounds, [&](const Sound* sound) { return sound->file == each.get(); })) return false;
        m_resources->give_back(each->resource);
        return true;
    });
}

// ---- begin and end

SoundId SoundPlayer::begin(const Effect& what, float now) {
    if (!(what.volume > 0)) return 0;
    return begin(what, nullptr, 0, 0, now, what.volume);
}

SoundId SoundPlayer::begin_at(const Effect& what, const Vector3& at, float near, float far, float now) {
    if (what.volume <= 0 && (m_master <= 0 || what.group != 2)) return 0;
    if (near <= far) return begin(what, &at, near, far, now, what.volume <= 0 ? 0 : what.volume);
    // The original asks for its name's limit and its group's time twice on this way: here by its own name, there by the ordinary one.
    GroupState& group = m_groups[what.group];
    if (!m_limits.allows(what.limited_as.hash()) || now - group.last_began < group.between) return 0;
    group.last_began = now;
    Effect anywhere = what;
    anywhere.limited_as = Effect{}.limited_as;
    return begin(anywhere, now);
}

SoundId SoundPlayer::begin(const Effect& what, const Vector3* at, float near, float far, float now, float volume) {
    const uint32_t limited_as = what.limited_as.hash();
    GroupState& group = m_groups[what.group];
    if (!m_limits.allows(limited_as) || !(group.between <= now - group.last_began)) return 0;
    group.last_began = now;
    const auto file = std::ranges::find(m_files, what.file, &Loaded::name);
    if (file == m_files.end()) {
        if (on_not_loaded) on_not_loaded(what.file);
        return 0;
    }
    Handle* const handle = new_handle(**file);
    if (!handle) return 0;
    Sound& sound = *handle->sound;
    if (at) sound.near = near, sound.far = far, sound.at = *at;
    sound.placed = at != nullptr;
    sound.pitch = what.pitch;
    sound.volume = volume < group.loudest ? volume : group.loudest;
    sound.group = what.group;
    sound.limited_as = limited_as;
    sound.length = -1;                               // 0x0019BB40
    sound.fade_in = what.fade_in;                    // 0x0019BB88
    set_silent(sound, m_silent >> what.group & 1);
    sound.held = m_held >> what.group & 1;
    if (!give_voice(sound, what.repeats)) {
        // Without a voice: this also takes one off its name's count, though it was never on it. One without a place keeps its handle and its sound
        // until end_all; that ends by itself, as with eight lost there are no more handles than voices.
        if (at) end(*handle);
        return 0;
    }
    m_playing.push_back(handle);
    m_limits.count(limited_as);
    return handle->id;
}

SoundPlayer::Handle* SoundPlayer::new_handle(const Loaded& file) {
    const auto free = std::ranges::find(m_handles, false, &Handle::used);
    if (free == m_handles.end()) return nullptr;
    Sound* const sound = new_sound(file);
    if (!sound) return nullptr;
    *free = {true, sound, ++m_last_id};              // 0x001B2044
    return &*free;
}

SoundPlayer::Sound* SoundPlayer::new_sound(const Loaded& file) {
    Sound* sound = nullptr;
    for (size_t looked = 0; looked < m_pool.size() && !sound; ++looked) {
        if (Sound& each = m_pool[size_t(m_next_sound)]; !each.used) sound = &each;
        m_next_sound = (m_next_sound + 1) % int(m_pool.size());
    }
    if (!sound) return nullptr;
    *sound = Sound{};                                // 0x001B9E28
    sound->file = &file;
    sound->used = true;
    m_sounds.push_back(sound);
    return sound;
}

bool SoundPlayer::heard(const Sound& sound) const { return std::ranges::find(m_heard, &sound) != m_heard.end(); }

bool SoundPlayer::give_voice(Sound& sound, bool repeats) {
    if (heard(sound) || m_heard.size() >= m_voices.size()) return false;
    Voice* voice = nullptr;
    for (size_t looked = 0; looked < m_voices.size() && !voice; ++looked) {
        m_last_voice = (m_last_voice + 1) % int(m_voices.size());
        Voice& each = m_voices[size_t(m_last_voice)];
        if (each.free && m_mixer.state(each.voice) == audio::State::Stop && each.status[0] == BufferStatus::Done) voice = &each;
    }
    const WaveFile& wave = sound.file->wave;
    if (!voice || !wave.good()) return false;        // FIX (A): a damaged file isn't heard

    m_mixer.free_voice(voice->voice);
    voice->voice = -1;
    voice->voice = m_mixer.alloc_voice(kVoicePriority, nullptr, nullptr);
    m_mixer.set_state(voice->voice, audio::State::Pause);   // 0x001E2A0C: until its first step
    voice->at = sound.at;
    voice->volume = sound.volume;
    voice->by_distance = 0;
    voice->near = sound.near, voice->far = sound.far;
    voice->placed = sound.placed;
    voice->free = false;
    voice->muffled = m_muffled >> sound.group & 1;
    voice->held = sound.held;
    voice->heard_volume = 1, voice->heard_pitch = 1, voice->left = voice->right = 1, voice->filtered = false;
    set_voice_volume(*voice, 0);
    // A file that loops but is asked for once isn't played: the voice has nothing (in 0x001ADEF4), and is over in the next step.
    if (repeats || !wave.loops) {
        ready_wave(m_mixer, voice->voice, wave, 0);
        uint32_t id = 0;
        for (audio::WaveBuffer& buffer : wave_buffers(wave, 0, repeats)) {
            buffer.id = ++id;
            if (!wave.loops) buffer.loop = repeats;   // the whole of it, over and over
            m_mixer.append(voice->voice, buffer);
        }
    }
    if (!voice->placed) set_voice_sides(*voice, 0.99f, 0.99f);
    sound.voice = m_last_voice;
    m_heard.push_back(&sound);
    return true;
}

void SoundPlayer::take_voice(Sound& sound) {
    if (!heard(sound) || sound.voice < 0) return;
    Voice& voice = m_voices[size_t(sound.voice)];
    voice.free = true;
    voice.volume = 0;
    set_voice_volume(voice, 0);
    set_voice_state(voice, audio::State::Stop);
    sound.voice = -1;
    std::erase(m_heard, &sound);
}

void SoundPlayer::remove(Sound& sound) {
    if (std::ranges::find(m_sounds, &sound) == m_sounds.end()) return;
    take_voice(sound);
    std::erase(m_sounds, &sound);
    sound.used = false;                              // 0x0019BBD8
    sound.file = nullptr;
}

void SoundPlayer::free_handle(Handle& handle) {
    if (!handle.used) return;
    m_limits.uncount(handle.sound->limited_as);      // 0x001BD3E0
    handle.used = false;
    handle.id = 0;
}

void SoundPlayer::end(Handle& handle) {
    std::erase(m_playing, &handle);
    remove(*handle.sound);
    free_handle(handle);
}

SoundPlayer::Handle* SoundPlayer::find(SoundId sound) {
    const auto found = std::ranges::find_if(m_handles, [sound](const Handle& each) { return each.used && each.id == sound; });
    return found == m_handles.end() ? nullptr : &*found;
}
const SoundPlayer::Handle* SoundPlayer::find(SoundId sound) const { return const_cast<SoundPlayer*>(this)->find(sound); }

bool SoundPlayer::is_heard(SoundId sound) const {
    const Handle* const handle = find(sound);
    return handle && heard(*handle->sound);
}

void SoundPlayer::stop(SoundId sound) {
    if (Handle* const handle = find(sound)) end(*handle);
}

void SoundPlayer::fade_out(SoundId id, float seconds, float after) {
    if (!is_heard(id)) return;
    Sound& sound = *find(id)->sound;                 // 0x0019BB40
    sound.length = after;
    sound.fade_out = seconds;
    sound.whole = sound.fade_in = sound.fading_in = sound.fading_out = 0;
}

void SoundPlayer::set_volume(SoundId id, float volume) {
    if (Handle* const handle = find(id)) (handle->sound->silent ? handle->sound->volume_kept : handle->sound->volume) = volume;
}
void SoundPlayer::set_pitch(SoundId id, float pitch) {
    if (Handle* const handle = find(id)) handle->sound->pitch = pitch;
}
void SoundPlayer::set_place(SoundId id, const Vector3& at) {
    if (Handle* const handle = find(id)) handle->sound->at = at;
}
void SoundPlayer::set_reach(SoundId id, float near, float far) {
    if (Handle* const handle = find(id)) handle->sound->near = near, handle->sound->far = far;
}

// ---- groups, the whole, and the ear

void SoundPlayer::set_group_volume(Group which, float volume, float seconds) {
    GroupState& group = m_groups[which];
    group.to = volume;
    if (seconds <= 0) group.now = volume, group.speed = 0;
    else group.speed = (volume - group.now) / seconds;
}

void SoundPlayer::step_groups(float delta) {
    for (GroupState& group : m_groups) {
        if (!differs(0, group.speed)) continue;
        const float now = group.now + delta * group.speed;
        const bool there = (group.speed > 0 && now > group.to) || (group.speed < 0 && now < group.to);
        group.now = there ? group.to : now;
        if (there) group.speed = 0;
    }
}

void SoundPlayer::hold_groups(uint32_t groups, bool held) {
    m_held = held ? m_held | groups : m_held & ~groups;
    for (Handle* const each : m_playing)             // 0x0013AFD4
        if (groups >> each->sound->group & 1) each->sound->held = held;
}

void SoundPlayer::silence_groups(uint32_t groups, bool silent) {
    m_silent = silent ? m_silent | groups : m_silent & ~groups;
    for (Handle* const each : m_playing)             // 0x0016CC00, 0x0016CBA4
        if (groups >> each->sound->group & 1) set_silent(*each->sound, silent);
}

void SoundPlayer::set_silent(Sound& sound, bool silent) {
    if (sound.silent == silent) return;
    sound.silent = silent;
    if (silent) sound.volume_kept = sound.volume, sound.volume = 0;
    else sound.volume = sound.volume_kept;
}

void SoundPlayer::set_master_volume(float volume) { m_master = 0.95f < volume ? 0.95f : volume; }

void SoundPlayer::muffle(int32_t hertz, float seconds) {
    m_filter_seconds = seconds;
    m_filter_to = hertz == -1 || hertz > kUnfiltered ? kUnfiltered : hertz;
    m_filter_time = 0;
    m_filter_from = m_filter;
}

void SoundPlayer::place_ear(const Vector3& at, const Vector3& looks_at, const Vector3& up) {
    m_ear = at;
    const Vector3 ahead = unit({looks_at.x - at.x, looks_at.y - at.y, looks_at.z - at.z}), over = unit(up);
    m_ear_side = {canonical(over.y * ahead.z - over.z * ahead.y), canonical(over.z * ahead.x - over.x * ahead.z), canonical(over.x * ahead.y - over.y * ahead.x)};
}

const SoundPlayer::Sound* SoundPlayer::look_at(SoundId sound) const {
    const Handle* const handle = find(sound);
    return handle ? handle->sound : nullptr;
}

uint32_t SoundPlayer::heard_of(const StringId& file) const {
    return uint32_t(std::ranges::count_if(m_playing, [&file](const Handle* each) { return each->sound->file && each->sound->file->name == file; }));
}

// ---- the step

// Left out: that the whole is louder or softer with headphones in the 3DS (0x004284C0, and the number at 0x00771E7C).
void SoundPlayer::step(float delta) {
    step_groups(delta);                              // the original does it with its streams, for each frame of its sound processor
    for (size_t i = 0; i < m_playing.size();) {
        Handle& each = *m_playing[i];
        if (heard(*each.sound)) {
            ++i;
            continue;
        }
        remove(*each.sound);
        free_handle(each);
        m_playing[i] = m_playing.back();
        m_playing.pop_back();
    }
    if (m_heard_master != m_master) m_mixer.set_master_volume(m_master);
    m_heard_master = m_master;
    if (m_goes_on) step_voices(delta);
}

void SoundPlayer::step_voices(float delta) {
    if (differs(float(m_filter_to), float(m_filter))) {
        m_filter_time += delta;
        if (m_filter_seconds <= m_filter_time) {
            m_filter = m_filter_to;
        } else {
            const float way = std::min(m_filter_time / m_filter_seconds, 1.0f);
            m_filter = crt::to_s32(float(m_filter_from) + way * float(m_filter_to - m_filter_from));
        }
    }
    for (size_t i = 0; i < m_heard.size();) {
        Sound& sound = *m_heard[i];
        Voice& voice = m_voices[size_t(sound.voice)];
        voice.volume = sound.volume;
        voice.held = sound.held;
        voice.at = sound.at;
        bool goes_on = true;
        if (voice.status[0] != BufferStatus::Wait) {   // so it is silent until the sound processor has begun it, and then until the next step
            const bool near_enough = place(sound, voice);
            goes_on = fade(delta, sound, voice) && near_enough;
        }
        if (goes_on && !(voice.status[0] == BufferStatus::Done && voice.status[1] == BufferStatus::Done)) {
            set_voice_state(voice, voice.held ? audio::State::Pause : audio::State::Play);
            ++i;
            continue;
        }
        voice.free = true;
        sound.voice = -1;
        m_heard.erase(m_heard.begin() + std::ptrdiff_t(i));
        set_voice_state(voice, audio::State::Stop);
    }
}

bool SoundPlayer::place(Sound& sound, Voice& voice) {
    float left = 1, right = 1, by_distance = 1;
    if (voice.placed) {
        const Vector3 to{m_ear.x - voice.at.x, m_ear.y - voice.at.y, m_ear.z - voice.at.z};
        const float distance = length_of(to);
        if (voice.far < distance) {
            set_voice_state(voice, audio::State::Stop);
            return false;
        }
        if (voice.near < distance) {
            by_distance = 1 - (distance - voice.near) / (voice.far - voice.near);
            if (by_distance < 0) by_distance = 0;
        }
        const float one = 1 / distance;
        float side = canonical(m_ear_side.x * (to.x * one) + m_ear_side.y * (to.y * one) + m_ear_side.z * (to.z * one));
        // Compared as whole numbers: where the ear is itself, side is no number, and counts as 0.6.
        if (std::bit_cast<uint32_t>(side) > std::bit_cast<uint32_t>(-0.6f)) side = -0.6f;
        else if (std::bit_cast<int32_t>(side) > std::bit_cast<int32_t>(0.6f)) side = 0.6f;
        if (side < 0) right = side + 1;
        else left = 1 - side;
    }
    if (by_distance > 0) set_voice_sides(voice, left * 0.99f, right * 0.99f);
    else set_voice_sides(voice, 0, 0);
    voice.by_distance = by_distance;
    const float pitch = sound.keeps_pitch ? sound.pitch : m_pitch * sound.pitch;
    if (differs(pitch, voice.heard_pitch)) {         // 0x00599464
        voice.heard_pitch = pitch < 0 ? 0 : pitch;   // 0x004286D0
        m_mixer.set_pitch(voice.voice, voice.heard_pitch);
    }
    set_voice_filter(voice, m_filter, voice.muffled && m_filter < kUnfiltered);
    return true;
}

bool SoundPlayer::fade(float delta, Sound& sound, Voice& voice) {
    const bool comes = sound.fade_in > 0 && sound.fade_in > sound.fading_in;
    const bool goes = sound.fade_out > 0 && sound.fade_out > sound.fading_out;
    const bool has_length = sound.length >= 0;
    bool is_over = true;                             // its length
    if (has_length && !comes) {
        sound.whole += delta;
        is_over = sound.length <= sound.whole;
        if (sound.length < sound.whole) sound.whole = sound.length;
    }
    const GroupState& group = m_groups[sound.group];
    const float by_group = group.now * group.by_music, own = voice.volume * voice.by_distance;
    if (!(has_length && is_over && !goes)) {         // so one with a length that comes in slowly ends at once
        if (!comes && !goes) {
            set_voice_volume(voice, by_group * own);
            return true;
        }
        float share = 1;
        if (comes) {
            sound.fading_in += delta;
            share = sound.fading_in / sound.fade_in;
        } else if (is_over) {
            sound.fading_out += delta;
            share = 1 - sound.fading_out / sound.fade_out;
        }
        share = !(share >= 0) ? 0 : share > 1 ? 1 : share;
        set_voice_volume(voice, by_group * (own * share));
        if ((!is_over && !goes) || share > 0) return true;
    }
    set_voice_state(voice, audio::State::Stop);
    return false;
}

// ---- a voice's settings

void SoundPlayer::set_voice_state(Voice& voice, audio::State state) {
    if (m_mixer.state(voice.voice) == state) return;
    if (state == audio::State::Stop) {
        voice.heard_volume = 0;
        m_mixer.set_volume(voice.voice, 0);
    }
    m_mixer.set_state(voice.voice, state);
}

void SoundPlayer::set_voice_volume(Voice& voice, float volume) {
    if (!differs(volume, voice.heard_volume)) return;
    voice.heard_volume = volume;
    m_mixer.set_volume(voice.voice, volume);
}

// The front and the rear alike. Left out: the reverb, on the first bus.
void SoundPlayer::set_voice_sides(Voice& voice, float left, float right) {
    voice.left = left, voice.right = right;
    const float gains[audio::kMixGains] = {left, right, left, right};
    m_mixer.set_mix(voice.voice, gains);
}

void SoundPlayer::set_voice_filter(Voice& voice, int32_t hertz, bool on) {
    if (!on && !voice.filtered) return;
    voice.filtered = on;
    if (on) {                                        // 0x00428644
        float sine, cosine;
        table_sin_cos(float(uint32_t(hertz) & 0xFFFF) * 0.008f, sine, cosine);
        const float k = 2 - cosine, share = std::sqrt(k * k - 1) - k;
        voice.filter[0] = int16_t(crt::to_s32((share + 1) * 32768));
        voice.filter[1] = int16_t(-crt::to_s32(share * 32768));
    }
    m_mixer.set_mono_filter(voice.voice, on, voice.filter[0], voice.filter[1]);
}

}  // namespace msr::sound
