// Our sound player on what tests/audio/sound_player.py sends, a call a line, numbers as their bits. After each it says what the call answered and
// all that the player keeps. The mixer mixes only when it is told to. No sound device is opened.
#include <cstdio>
#include <iostream>
#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "game/resource/resource_manager.h"
#include "player_look.h"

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
            const float delta = real();
            player->frame(delta);
            player->step(delta);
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
