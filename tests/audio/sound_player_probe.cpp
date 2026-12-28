// Our sound player on what tests/audio/sound_player.py sends, a call a line, numbers as their bits. After each it says what the call answered and
// all that the player keeps. The mixer mixes only when it is told to. No sound device is opened.
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/file/devices.h"
#include "game/resource/resource_manager.h"
#include "game/sound/sound_player.h"

using namespace msr;
using namespace msr::sound;

namespace {

std::map<std::string, std::vector<uint8_t>> g_files;

class DrawnFile : public file::File {
 public:
    explicit DrawnFile(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}
    data::Bytes bytes() const override { return bytes_; }
 private:
    std::vector<uint8_t> bytes_;                      // its own, so that a sanitizer sees who reads it afterwards
};

class DrawnFiles : public file::Device {
 public:
    DrawnFiles() : Device(StringId("drawn")) {}
    bool open() override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    file::Status info(const StringId& name, file::Info* out) override {
        out->exists = g_files.contains(name.c_str());
        return out->exists ? file::Status{} : file::Status::NotFound;
    }
    file::Status open_file(const StringId& name, file::FilePtr* out) override {
        const auto found = g_files.find(name.c_str());
        if (found == g_files.end()) return file::Status::NotFound;
        if (out) *out = std::make_unique<DrawnFile>(found->second);
        return file::Status{};
    }
};

std::istringstream g_line;

std::string word() {
    std::string out;
    g_line >> out;
    return out;
}
uint32_t number() { return uint32_t(std::stoul(word(), nullptr, 16)); }
float real() { return std::bit_cast<float>(number()); }
Vector3 vector() {
    const float x = real(), y = real();
    return {x, y, real()};
}
std::vector<uint8_t> bytes() {
    const std::string hex = word();
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) out.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return out;
}
void say(float value) { std::printf(" %x", std::bit_cast<uint32_t>(value)); }
template <class... Rest> void say(float value, Rest... rest) { say(value), say(rest...); }

}  // namespace

struct msr::sound::SoundPlayerLook {
    static void all(const SoundPlayer& of) {
        const auto place_of = [&of](const SoundPlayer::Sound* sound) { return sound - of.m_pool.data(); };
        std::printf("playing");
        for (const SoundPlayer::Handle* each : of.m_playing) std::printf(" %td:%td", each - of.m_handles.data(), place_of(each->sound));
        std::printf("\nsounds");
        for (const SoundPlayer::Sound* each : of.m_sounds) std::printf(" %td", place_of(each));
        std::printf("\nheard");
        for (const SoundPlayer::Sound* each : of.m_heard) std::printf(" %td", place_of(each));
        for (const SoundPlayer::Sound* each : of.m_sounds) {
            std::printf("\nsound %td %d %u %d%d%d", place_of(each), each->voice, each->group, each->placed, each->silent, each->held);
            say(each->at.x, each->at.y, each->at.z, each->volume, each->far, each->near, each->pitch, each->fading_in, each->fading_out, each->fade_in, each->fade_out, each->whole,
                each->length);
            if (each->silent) say(each->volume_kept);
            std::printf(" %x", each->limited_as);
        }
        std::printf("\n");
        for (const SoundPlayer::Voice& each : of.m_voices) {
            std::printf("voice %d%d%d%d state %d", each.free, each.placed, each.muffled, each.held, int(of.m_mixer.state(each.voice)));
            say(each.volume, each.heard_volume);
            if (!each.free) {
                say(each.at.x, each.at.y, each.at.z, each.by_distance, each.near, each.far, each.heard_pitch, each.left, each.right);
                if (each.filtered) std::printf(" %d %d", each.filter[0], each.filter[1]);
            }
            std::printf("\n");
        }
        std::printf("limits");
        for (const SoundLimits::Limit& each : of.m_limits.m_limits) std::printf(" %x:%u:%u", each.name, each.most, each.now);
        std::printf("\ngroups %x %x", of.m_silent, of.m_held);
        for (const auto& each : of.m_groups) say(each.last_began, each.now, each.speed, each.to);
        std::printf("\nfilter %d %d %d", of.m_filter, of.m_filter_from, of.m_filter_to);
        say(of.m_filter_seconds, of.m_filter_time, of.m_heard_master, of.m_ear.x, of.m_ear.y, of.m_ear.z, of.m_ear_side.x, of.m_ear_side.y, of.m_ear_side.z);
        std::printf("\nnext %d %d %u\n", of.m_last_voice, of.m_next_sound, of.m_last_id);
        std::printf("files %zu leaving %zu\n", of.m_files.size(), of.m_leaving.size());
    }
    static void statuses(const SoundPlayer& of) {
        std::printf("statuses");
        for (const SoundPlayer::Voice& each : of.m_voices) std::printf(" %d%d", int(each.status[0]) + 1, int(each.status[1]) + 1);
        std::printf("\n");
    }
};

int main() {
    crt::set_game_float_mode();
    file::Registry devices;
    devices.add(std::make_unique<DrawnFiles>());
    devices.set_default(StringId("drawn"));
    const auto resources = resource::start_resources(&devices);
    audio::Mixer mixer;
    auto player = std::make_unique<SoundPlayer>(mixer);
    int mixed = 0;
    for (std::string line; std::getline(std::cin, line);) {
        g_line = std::istringstream(line);
        const std::string what = word();
        uint32_t answer = 0;
        if (what == "file") {
            const std::string name = word();
            g_files[name] = bytes();
        } else if (what == "limits") {
            const auto file = bytes();
            player->start(file);
        } else if (what == "load") {
            answer = player->load(*resources, StringId(word().c_str()));
        } else if (what == "unload") {
            answer = player->unload(StringId(word().c_str()));
        } else if (what == "end_all") {
            const bool also_heard = number() != 0;
            player->end_all(also_heard, number() != 0);
        } else if (what == "begin" || what == "begin_at") {
            Effect effect;
            effect.file = StringId(word().c_str());
            effect.limited_as = StringId(word().c_str());
            effect.volume = real(), effect.pitch = real(), effect.fade_in = real();
            effect.group = Group(number());
            effect.repeats = number() != 0;
            const float now = real();
            if (what == "begin") {
                answer = player->begin(effect, now);
            } else {
                const Vector3 at = vector();
                const float near = real();
                answer = player->begin_at(effect, at, near, real(), now);
            }
        } else if (what == "stop") {
            player->stop(number());
        } else if (what == "fade") {
            const SoundId id = number();
            const float seconds = real();
            player->fade_out(id, seconds, real());
        } else if (what == "volume") {
            const SoundId id = number();
            player->set_volume(id, real());
        } else if (what == "pitch") {
            const SoundId id = number();
            player->set_pitch(id, real());
        } else if (what == "place") {
            const SoundId id = number();
            player->set_place(id, vector());
        } else if (what == "reach") {
            const SoundId id = number();
            const float near = real();
            player->set_reach(id, near, real());
        } else if (what == "group") {
            const auto group = Group(number());
            const float volume = real();
            player->set_group_volume(group, volume, real());
        } else if (what == "hold") {
            const uint32_t groups = number();
            player->hold_groups(groups, number() != 0);
        } else if (what == "silence") {
            const uint32_t groups = number();
            player->silence_groups(groups, number() != 0);
        } else if (what == "master") {
            player->set_master_volume(real());
        } else if (what == "muffle") {
            const auto hertz = int32_t(number());
            player->muffle(hertz, real());
        } else if (what == "ear") {
            const Vector3 at = vector(), looks_at = vector();
            player->place_ear(at, looks_at, vector());
        } else if (what == "goes") {
            player->m_goes_on = number() != 0;
        } else if (what == "step") {
            player->step(real());
        } else if (what == "mix") {
            for (uint32_t frames = number(); frames; --frames, ++mixed) {
                int16_t out[2 * audio::kFramePairs];
                mixer.mix_frame(out);
            }
            SoundPlayerLook::statuses(*player);
        } else {
            return 1;
        }
        std::printf("answer %x\n", answer);
        SoundPlayerLook::all(*player);
        std::puts(".");
        std::fflush(stdout);
    }
    player.reset();
    std::printf("resources left %zu\n", resources->count());
}
