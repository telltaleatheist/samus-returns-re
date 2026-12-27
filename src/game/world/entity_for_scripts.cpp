// What a script can ask of an entity and tell it. docs/entities.md, "What a script can do with it".
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/callbacks_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

constinit CClass CEntity::s_class = a_class<CEntity, CTypedObject>("CEntity");

void CEntity::declare(Declare<CEntity>& d) {
    d.read_only<&CEntity::its_name>("sName");
    d.read_only<&CEntity::is_in_view>("bIsInFrustum");
    d.property<&CEntity::its_place, &CEntity::set_place>("vPos", {0.0f, 0.0f, 0.0f});
    d.property<&CEntity::its_angles, &CEntity::set_angles>("vAng", {0.0f, 0.0f, 0.0f});
    d.function<&CEntity::play_loop>("PlayEntityLoop");
    d.function<&CEntity::stop_loop>("StopEntityLoop");
    d.function<&CEntity::stop_loop_with_fade>("StopEntityLoopWithFade");
    d.function<&CEntity::delete_me>("DelMe");
    d.function<&CEntity::delete_me_in>("DelMeIn");
    d.function<&CEntity::enable>("Enable");
    d.function<&CEntity::disable>("Disable");
    d.function<&CEntity::set_visible>("SetVisible");
}

bool CEntity::is_in_view() const { return stands_on_screen(*this); }

// The matrix may have to be asked for them, which changes nothing that shows.
Vector3 CEntity::its_angles() const { return const_cast<ObjectPlace&>(place).angles(); }

void CEntity::set_angles(const Vector3& to) {
    place.take_angles(to);
    was_turned = true;
}

void CEntity::play_loop(const char* sound, float volume, float nearest, float farthest, float pitch, bool stops_with_action) {
    auto* const sounds = dynamic_cast<EntitySounds*>(way(Way::kAudio));
    if (!sounds) return;
    static const StringId kNoJoint(""), kGroup("DEFAULT");
    SoundAsked asked;
    asked.sound = StringId(sound), asked.joint = kNoJoint, asked.group = kGroup;
    asked.volume = volume, asked.nearest = nearest, asked.farthest = farthest, asked.pitch = pitch;
    asked.loops = true, asked.stops_with_action = stops_with_action, asked.stops_with_entity = true;
    sounds->play(asked);
}

// FIX (A): the original reads through null when it has no audio part.
void CEntity::stop_loop_with_fade(const char* sound, float seconds) {
    if (auto* const sounds = dynamic_cast<EntitySounds*>(way(Way::kAudio))) sounds->stop(StringId(sound), seconds);
}

void CEntity::delete_me() { game_entities().delete_later(*this); }

void CEntity::delete_me_in(float seconds) {
    if (seconds_left < 0) seconds_left = seconds;
}

}  // namespace msr::game
