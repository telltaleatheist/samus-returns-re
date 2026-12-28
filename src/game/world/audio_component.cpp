#include "game/world/audio_component.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "crt/random.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/model_joint.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using sound::SoundId;

constinit CClass CAudioComponent::s_class = a_class<CAudioComponent, CComponent>("CAudioComponent");

namespace {

// Until the player of sounds has found it to be over.
bool is_known(SoundId sound) { return look_at_sound(sound) != nullptr; }

constexpr float kSame = 0.001f;
bool is_nothing(float seconds) { return !(0 < seconds - kSame || seconds + kSame < 0); }
bool is_the_same(float a, float b) { return a - kSame <= b && b <= a + kSame; }

sound::Effect effect_of(const CAudioComponent::Playing& of, int32_t group, bool loops) {
    sound::Effect what;
    what.file = of.file, what.limited_as = of.limited_as;
    what.volume = of.volume, what.pitch = of.pitch, what.fade_in = of.fade_in;
    what.group = sound::Group(group), what.repeats = loops;
    return what;
}

float square(const Vector3& a, const Vector3& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}

}  // namespace

void stop_sounds_of(const CEntity& entity, bool with_action, bool with_entity) {
    if (auto* const sounds = dynamic_cast<CAudioComponent*>(entity.way(Way::kAudio))) sounds->stop_those(with_action, with_entity);
}

void stop_all_sounds_of(const CEntity& entity) {
    if (auto* const sounds = dynamic_cast<CAudioComponent*>(entity.way(Way::kAudio))) sounds->stop_all();
}

CAudioComponent::~CAudioComponent() { stop_those(true, true); }

// Not while the screen goes dark on the way to another area, for the player; for all others not while the game ends with the player's death. 0x0019DBB0, 0x005A4244
bool CAudioComponent::may_not_sound_now() const {
    if (entity == game_entities().m_player.get()) return crossing_fade().is_out;
    const auto* const mode = g_game ? dynamic_cast<const IngameMode*>(g_game->m_mode) : nullptr;
    return mode && mode->m_end != 0;
}

// Its class may say how many of a file are heard at once, whoever's they are.
bool CAudioComponent::is_one_too_many(const StringId& file) const {
    const int32_t most = entity->actor_class ? entity->actor_class->m110 : -1;
    return most >= 0 && uint32_t(most) <= sounds_heard_of(file);
}

SoundId CAudioComponent::begin(const Playing& of, int32_t group, bool loops) const {
    if (!enabled() || is_one_too_many(of.file)) return 0;
    return begin_sound_at(effect_of(of, group, loops), of.at, of.near, of.far);
}

Vector3 CAudioComponent::place_of(const StringId& joint) const {
    static const StringId kNone(""), kRoot("DC_Root"), kBlank(" ");
    Vector3 at;
    if (joint == kNone || joint == kRoot || joint == kBlank || !place_of_joint(*entity, joint, &at)) return entity->place.place();
    return at;
}

// @ 0x002D12FC, and 0x002D184C for one that stays where it began
uint32_t CAudioComponent::play(const SoundAsked& asked) {
    if (!enabled()) return 0;
    auto known = std::ranges::find(m_sounds, asked.sound, &Playing::file);
    const bool is_heard = known != m_sounds.end() && is_known(known->sound);
    if (is_heard && known->flags & kLoops && !known->stopped) return known->sound;
    if (may_not_sound_now()) return 0;
    if (!asked.follows && is_one_too_many(asked.sound)) return 0;

    Playing its;
    its.file = asked.sound, its.joint = asked.joint, its.limited_as = asked.group;
    its.near = asked.nearest, its.far = asked.farthest, its.volume = asked.volume, its.pitch = asked.pitch;
    its.fade_in = asked.fade_in, its.fade_out = asked.fade_out;
    its.flags = (asked.loops ? kLoops : 0) | (asked.follows ? kFollows : 0) | (asked.stops_with_action ? kWithAction : 0) | (asked.stops_with_entity ? kWithEntity : 0) | (asked.ends_far_off ? kEndsFarOff : 0);
    if (asked.follows) {
        its.at = place_of(asked.joint);
        // A joint that is still at 0, 0, 0 wasn't placed yet: the second of the model's is followed instead.
        const Vector3& at = its.at;
        if (is_the_same(at.x, 0) && is_the_same(at.y, 0) && is_the_same(at.z, 0)) {
            its.at = entity->place.place();
            if (const StringId* const second = second_joint(*entity)) its.joint = *second;
        }
        its.sound = begin(its, asked.type, asked.loops);
    } else {
        its.joint = StringId("");                    // the original keeps none
        its.at = asked.joint == StringId("") || !place_of_joint(*entity, asked.joint, &its.at) ? entity->place.place() : its.at;
        its.sound = begin_sound_at(effect_of(its, asked.type, asked.loops), its.at, its.near, its.far);
        if (its.sound) place_sound(its.sound, its.at);
    }
    const SoundId begun = its.sound;
    if (!begun && !asked.loops) return 0;            // one that loops is tried again in each step
    if (known != m_sounds.end() && !is_heard && known->flags & kLoops) *known = std::move(its);
    else m_sounds.push_back(std::move(its));
    return begun;
}

void CAudioComponent::end(Playing& each, float fade_out, float after) {
    if (is_nothing(fade_out)) stop_sound(each.sound);
    else fade_sound_out(each.sound, fade_out, after);
    each.stopped = true;
}

// Below 0: as long as was said when it began. One that already goes in that time goes on so.
void CAudioComponent::stop(const StringId& sound, float fade_out, float after) {
    for (Playing& each : m_sounds) {
        if (each.file != sound) continue;
        const float seconds = fade_out < 0 ? each.fade_out : fade_out;
        const auto* const heard = each.stopped && !is_nothing(seconds) ? look_at_sound(each.sound) : nullptr;
        if (!heard || !is_the_same(seconds, heard->fade_out)) end(each, seconds, after);
    }
}

// Without a fade it stops at once, however many seconds were said.
void CAudioComponent::stop_later(uint32_t which, float fade_out, float seconds) {
    if (!is_known(which)) return;
    for (Playing& each : m_sounds) {
        if (each.sound != which) continue;
        const float its = fade_out < 0 ? each.fade_out : fade_out;
        const auto* const heard = each.stopped && !is_nothing(its) ? look_at_sound(which) : nullptr;
        if (heard && is_the_same(its, heard->fade_out)) continue;
        return end(each, its, seconds);
    }
}

void CAudioComponent::stop_those(bool with_action, bool with_entity) {
    for (Playing& each : m_sounds) {
        const bool goes = (with_action && each.flags & kWithAction) || (with_entity && each.flags & (kWithAction | kWithEntity)) || (!with_action && !with_entity);
        if (each.stopped || !goes) continue;
        if (each.fade_out <= 0) stop_sound(each.sound);
        else fade_sound_out(each.sound, each.fade_out, -1);
        each.stopped = true;
    }
}

void CAudioComponent::stop_all() {
    for (const Playing& each : m_sounds) stop_sound(each.sound);
    m_sounds.clear();
}

SoundId CAudioComponent::heard(const StringId& sound) const {
    const auto found = std::ranges::find(m_sounds, sound, &Playing::file);
    return found != m_sounds.end() && is_known(found->sound) ? found->sound : 0;
}

void CAudioComponent::drop_those_over() {
    for (size_t i = 0; i < m_sounds.size();) {
        const Playing& each = m_sounds[i];
        if (is_known(each.sound) || (!each.stopped && each.flags & kLoops)) {
            ++i;
            continue;
        }
        if (i + 1 != m_sounds.size()) m_sounds[i] = std::move(m_sounds.back());
        m_sounds.pop_back();
    }
}

void CAudioComponent::take_along() {
    for (Playing& each : m_sounds) {
        if (!(each.flags & kFollows)) continue;
        each.at = place_of(each.joint);
        place_sound(each.sound, each.at);
    }
}

void CAudioComponent::stop_far(Playing& each) {
    const auto* const heard = look_at_sound(each.sound);
    if (!heard) return;
    each.pitch = heard->pitch, each.volume = heard->volume, each.fade_in = heard->fading_in, each.at = heard->at;
    each.near = heard->near, each.far = heard->far;
    stop_sound(std::exchange(each.sound, 0));
}

// One that is too far off to be heard ends, so that another may have its voice. One that loops begins again as the ear comes near.
void CAudioComponent::near_or_far(Playing& each, const Vector3& ear) {
    const float distance = square(each.at, ear);
    if (each.flags & kEndsFarOff && each.near < each.far) {
        const bool is_near = entity && std::fabs(ear.x - each.at.x) <= each.far && std::fabs(ear.y - each.at.y) <= each.far && distance <= each.far * each.far;
        if (!is_near) return stop_far(each);
    }
    static const StringId kNoSound("[empty]");
    if (!(each.flags & kLoops) || is_known(each.sound) || !(0 < each.volume) || each.stopped || each.file == kNoSound) return;
    if (each.near <= each.far) {
        if (distance < each.far * each.far) each.sound = begin(each, sound::kEffects, true);
    } else {
        each.sound = begin_sound(effect_of(each, sound::kEffects, true));
    }
}

void CAudioComponent::step(float) {
    drop_those_over();
    take_along();
    const Vector3 ear = sound_ear();
    for (Playing& each : m_sounds) near_or_far(each, ear);
}

// FIX (A), here and below: the original reads through null when the entity has no audio part.
SoundId sound_of(const CEntity& entity, const StringId& file, const ItsSound& how) {
    static const StringId kNoJoint(""), kGroup("DEFAULT");
    auto* const its = dynamic_cast<EntitySounds*>(entity.way(Way::kAudio));
    if (!its) return 0;
    SoundAsked asked;
    asked.sound = file, asked.joint = kNoJoint, asked.group = how.group ? *how.group : kGroup;
    asked.volume = how.volume, asked.nearest = how.near, asked.farthest = how.far, asked.pitch = how.pitch;
    asked.fade_in = how.fade_in, asked.loops = how.loops, asked.stops_with_action = how.ends_with_action, asked.stops_with_entity = how.ends_with_entity;
    asked.follows = how.follows, asked.ends_far_off = how.ends_far_off;
    return its->play(asked);
}

void end_sound_of(const CEntity& entity, const StringId& file, float fade_out) {
    if (auto* const its = dynamic_cast<EntitySounds*>(entity.way(Way::kAudio))) its->stop(file, fade_out);
}

void end_sound(const CEntity& entity, SoundId& which, float fade_out) {
    if (!sound_is_heard(which)) return;
    if (auto* const its = dynamic_cast<EntitySounds*>(entity.way(Way::kAudio))) its->stop_later(which, fade_out, 0);
    which = 0;
}

const StringId& any_of(std::initializer_list<const StringId*> files) {
    return *files.begin()[size_t(crt::random()) % files.size()];
}

}  // namespace msr::game
