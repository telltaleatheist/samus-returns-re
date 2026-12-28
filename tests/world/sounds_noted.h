// Notes what ours asks to be heard. sounds_noted.py has the original's side, and the same lines.
#pragma once
#include <bit>
#include <cstdint>
#include <cstdio>
#include <string>

#include "game/sound/game_sounds.h"
#include "game/world/callbacks_component.h"

namespace {

std::string sounds_asked;                            // a line for each

void add_sound_number(float value) {
    char text[10];
    std::snprintf(text, sizeof text, " %x", std::bit_cast<uint32_t>(value));
    sounds_asked += text;
}

// The audio part of an entity whose sounds are noted: put it at Way::kAudio. What it plays is heard until it is stopped.
struct SoundsNoted : msr::game::EntitySounds {
    uint32_t last = 0;
    uint32_t play(const msr::game::SoundAsked& a) override {
        sounds_asked += std::string("sound ") + a.sound.c_str();
        for (const float value : {a.volume, a.nearest, a.farthest, a.pitch, a.fade_in}) add_sound_number(value);
        for (const bool is : {a.loops, a.stops_with_action, a.follows, a.stops_with_entity, a.ends_far_off}) sounds_asked += is ? " 1" : " 0";
        sounds_asked += "\n";
        return ++last;
    }
    void stop(const msr::StringId& sound, float fade_out, float) override { sounds_asked += std::string("ends ") + sound.c_str(), add_sound_number(fade_out), sounds_asked += "\n"; }
    void stop_later(uint32_t which, float fade_out, float seconds) override {
        if (which) sounds_asked += "stops", add_sound_number(fade_out), add_sound_number(seconds), sounds_asked += "\n";
    }
};

// And those that begin at a place, or everywhere.
void listen_to_sounds() {
    msr::game::on_sound_asked = [](const msr::sound::Effect& what, const msr::Vector3* at, float near, float far) {
        sounds_asked += std::string("sound of ") + what.limited_as.c_str() + ": " + what.file.c_str();
        add_sound_number(what.volume);
        if (at) add_sound_number(near), add_sound_number(far);
        add_sound_number(what.pitch), add_sound_number(what.fade_in);
        if (at) sounds_asked += " at", add_sound_number(at->x), add_sound_number(at->y), add_sound_number(at->z);
        sounds_asked += what.repeats ? " 1\n" : " 0\n";
    };
}

void say_sounds() { std::fputs(sounds_asked.c_str(), stdout), sounds_asked.clear(); }

}  // namespace
