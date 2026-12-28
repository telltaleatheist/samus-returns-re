// An entity's audio part on what tests/world/audio_component.py sends, with a real player of sounds. After each call it says the answer, all that the
// part keeps and all that the player does. No sound device is opened.
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/resource/resource_manager.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_joint.h"
#include "game/world/scenario_entities.h"
#include "player_look.h"

using namespace msr::game;

namespace {

std::map<std::string, Vector3> joints;               // of its model, by name
StringId second;

SoundAsked asked() {
    SoundAsked out;
    out.type = int32_t(number());
    out.sound = StringId(word().c_str());
    const std::string joint = word();
    out.joint = StringId(joint == "-" ? "" : joint == "_" ? " " : joint.c_str());
    out.group = StringId(word().c_str());
    out.volume = real(), out.nearest = real(), out.farthest = real(), out.pitch = real(), out.fade_in = real(), out.fade_out = real();
    out.loops = number(), out.stops_with_action = number(), out.stops_with_entity = number(), out.follows = number(), out.ends_far_off = number();
    return out;
}

void show(const CAudioComponent& part) {
    for (const CAudioComponent::Playing& each : part.m_sounds) {
        const bool follows = each.flags & CAudioComponent::kFollows;
        std::printf("has %s %s %s %x", each.file.c_str(), follows ? each.joint.c_str() : "", each.limited_as.c_str(), look_at_sound(each.sound) ? each.sound : 0);
        say(each.at.x, each.at.y, each.at.z, each.near, each.far, each.volume, each.pitch, each.fade_in, each.fade_out);
        std::printf(" %d %x\n", each.stopped, each.flags);
    }
}

}  // namespace

// Where the joints are is told.
bool msr::game::place_of_joint(const CEntity&, const StringId& name, Vector3* out) {
    const auto found = joints.find(name.c_str());
    if (found == joints.end()) return false;
    *out = found->second;
    return true;
}
const StringId* msr::game::second_joint(const CEntity&) { return second.empty() ? nullptr : &second; }

int main() {
    crt::set_game_float_mode();
    file::Registry devices;
    devices.add(std::make_unique<DrawnFiles>());
    devices.set_default(StringId("drawn"));
    const auto resources = resource::start_resources(&devices);
    audio::Mixer mixer;
    SoundPlayer player(mixer);
    g_sounds = &player;
    GameClock clock;
    g_clock = &clock;
    GameObject game;
    g_game = &game;
    IngameMode mode;
    game.m_mode = &mode;
    CCharClass kind;
    kind.m110 = -1;
    ScenarioEntities* const some_group = reinterpret_cast<ScenarioEntities*>(&kind);   // never looked into
    CEntity entity;
    entity.actor_class = &kind;
    CAudioComponent part;
    part.entity = &entity;
    for (std::string line; std::getline(std::cin, line);) {
        g_line = std::istringstream(line);
        const std::string what = word();
        uint32_t answer = 0;
        if (what == "file") {
            const std::string name = word();
            g_files[name] = bytes();
        } else if (what == "limits") {
            const auto file = bytes();
            player.start(file);
        } else if (what == "load") {
            answer = player.load(*resources, StringId(word().c_str()));
        } else if (what == "entity") {
            entity.on = number(), entity.waits_for_group = number(), entity.group = number() ? some_group : nullptr, part.is_enabled = number();
            kind.m110 = int32_t(number());
            game_entities().m_player = EntityHandle(number() ? &entity : nullptr);
            game.m_first_fade.m_is_out = number(), mode.m_end = uint8_t(number());
        } else if (what == "at") {
            entity.place.put_at(vector());
        } else if (what == "joints") {
            joints.clear();
            second = StringId();
            for (std::string name = word(); !name.empty(); name = word()) {
                joints[name] = vector();
                if (joints.size() == 2) second = StringId(name.c_str());
            }
        } else if (what == "now") {
            clock.m_total = real();
        } else if (what == "play") {
            answer = part.play(asked());
        } else if (what == "part") {
            part.step(real());
        } else if (what == "ends") {
            const std::string name = word();
            const float fade = real();
            part.stop(StringId(name.c_str()), fade, real());
        } else if (what == "later") {
            const uint32_t which = number();
            const float fade = real();
            part.stop_later(which, fade, real());
        } else if (what == "those") {
            const bool with_action = number();
            part.stop_those(with_action, number());
        } else if (what == "all") {
            part.stop_all();
        } else if (what == "heard") {
            answer = part.heard(StringId(word().c_str()));
        } else if (what == "volume") {
            const SoundId id = number();
            player.set_volume(id, real());
        } else if (what == "pitch") {
            const SoundId id = number();
            player.set_pitch(id, real());
        } else if (what == "ear") {
            const Vector3 at = vector(), looks_at = vector();
            player.place_ear(at, looks_at, vector());
        } else if (what == "step") {
            player.step(real());
        } else if (what == "mix") {
            for (uint32_t frames = number(); frames; --frames) {
                int16_t out[2 * audio::kFramePairs];
                mixer.mix_frame(out);
            }
            SoundPlayerLook::statuses(player);
        } else {
            return 1;
        }
        std::printf("answer %x\n", answer);
        show(part);
        SoundPlayerLook::all(player);
        std::puts(".");
        std::fflush(stdout);
    }
    entity.group = nullptr, entity.actor_class = nullptr, game.m_mode = nullptr;
    g_sounds = nullptr;
}
