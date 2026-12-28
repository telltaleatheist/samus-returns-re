// What the probes share that have a player of sounds read calls and tell all that it keeps: drawn sound files, the numbers of a line, and SoundPlayerLook.
#pragma once
#include <bit>
#include <cstdio>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/devices.h"
#include "game/math/vector3.h"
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
    explicit DrawnFiles(const char* name = "drawn") : Device(StringId(name)) {}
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
[[maybe_unused]] Vector3 vector() {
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
