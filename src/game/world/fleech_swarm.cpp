#include "game/world/fleech_swarm.h"

#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;
using sound::SoundId;

constinit CClass CCharClassFleechSwarmAIComponent::s_class = a_class<CCharClassFleechSwarmAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassFleechSwarmAIComponent");
constinit CClass CFleechSwarmAIComponent::s_class = a_class<CFleechSwarmAIComponent, CBehaviorTreeAIComponent>("CFleechSwarmAIComponent");
constinit CClass CCharClassFleechSwarmMovement::s_class = a_class<CCharClassFleechSwarmMovement, CCharClassDummyMovement>("CCharClassFleechSwarmMovement");
constinit CClass CFleechSwarmMovement::s_class = a_class<CFleechSwarmMovement, CDummyMovement>("CFleechSwarmMovement");
constinit CClass CFleechSwarmNavigationComponent::s_class = a_class<CFleechSwarmNavigationComponent, CAINavigationComponent>("CFleechSwarmNavigationComponent");
constinit CClass CFleechSwarmEffectsComponent::s_class = a_class<CFleechSwarmEffectsComponent, CComponent>("CFleechSwarmEffectsComponent");

namespace {

EntitySounds* sounds_of(const CEntity& entity) { return dynamic_cast<EntitySounds*>(entity.way(Way::kAudio)); }
CFXComponent* effects_of(const CEntity* entity) { return entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr; }
StringId file(const String& of) { return StringId(of.c_str()); }

// One that goes on until it is ended. FIX (A): the original reads through null when the entity has no audio part.
SoundId begin_loop(const CEntity& entity, SoundAsked asked) {
    EntitySounds* const its = sounds_of(entity);
    asked.joint = StringId(""), asked.group = StringId("DEFAULT"), asked.loops = true;
    return its ? its->play(asked) : 0;
}

void end_loop(const CEntity& entity, SoundId which, float fade_out) {
    if (EntitySounds* const its = sound_is_heard(which) ? sounds_of(entity) : nullptr) its->stop_later(which, fade_out, 0);
}

}  // namespace

void CCharClassFleechSwarmMovement::declare(Declare<CCharClassFleechSwarmMovement>& d) {
    d.field<&CCharClassFleechSwarmMovement::m_top_speed>("m_fMaxSpeed", 100.0f);
    d.field<&CCharClassFleechSwarmMovement::m_speed_up>("m_fMaxAccel", 1.0f);
}

void CCharClassFleechSwarmAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = false;
    m_same_from_both_sides = true;
}

void CFleechSwarmAIComponent::sound(bool pursues) {
    const CFleechSwarmSound& files = CFleechSwarmSound::s_tunable;
    end_loop(*entity, m_sound, 0);
    SoundAsked asked;
    asked.sound = file(pursues ? files.pursuit : files.relax);
    asked.volume = 0.6f, asked.nearest = 400, asked.farthest = 1500, asked.pitch = 1, asked.fade_in = 0.7f, asked.fade_out = 1.3f, asked.stops_with_entity = true;
    m_sound = begin_loop(*entity, asked);
    m_pursues = pursues;
}

void CFleechSwarmAIComponent::begin_play() {
    CBehaviorTreeAIComponent::begin_play();
    m_sound = 0;                                     // the one before isn't ended
    sound(false);
}

void CFleechSwarmAIComponent::step(float delta) {
    CBehaviorTreeAIComponent::step(delta);
    const CEntity* const target = target_of(*entity);
    const bool pursues = target && is_inside_spawn_shape(*target, false) && g_game->m_waters < 1;
    if (pursues != m_pursues) sound(pursues);
}

HitResult CFleechSwarmAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    return HitResult::kCannotBeHurt;
}

void CFleechSwarmMovement::take_settings(CCharClassComponent* its, bool its_own) {
    CDummyMovement::take_settings(its, its_own);
    m_its = dynamic_cast<const CCharClassFleechSwarmMovement*>(its);
}

void CFleechSwarmMovement::step(float delta) {
    if (const CEntity* const on = m_on.get()) {
        const EntityLists& all = game_entities();
        CEntity *const first = all.m_first_player.get(), *const second = all.m_second_player.get(), *const plays = all.m_player.get();
        if (on == first && second && plays == second) hang_on(*second, nullptr);
        else if (on == second && first && plays == first) hang_on(*first, nullptr);
    }
    CDummyMovement::step(delta);
}

void CFleechSwarmMovement::ask_to_go(const Vector3* to, const Vector3* to_look, const float* much) {
    if (to) way = *to;
    if (to_look) look = *to_look;
    if (much) {
        m_asked_much = *much;
        const float left = canonical(*much - how_much);
        m_change = canonical(float((left > 0) - (left < 0)) * (m_its ? m_its->m_speed_up : 0));   // FIX (A): without settings the original reads through null
    }
    was_asked = true;
}

void CFleechSwarmMovement::ask_to_go_there(const Vector3& to, const Vector3& to_look, float much, const Vector3& there) {
    ask_to_go(&to, &to_look, &much);
    m_there = there;
}

// By the speed of the last step; what it was asked for counts from the next one on.
Vector3 CFleechSwarmMovement::place_by_speed(float delta) {
    how_much = canonical(how_much + canonical(m_change * delta));
    if ((m_change > 0 && m_asked_much < how_much) || (m_change < 0 && m_asked_much > how_much)) how_much = m_asked_much, m_change = 0;
    Vector3 to{canonical(origin.x + canonical(real_speed.x * delta)), canonical(origin.y + canonical(real_speed.y * delta)), canonical(origin.z + canonical(real_speed.z * delta))};
    const auto part = [](float from, float there, float by) { return canonical(canonical(from - there) * canonical(by - there)); };
    const float ahead = canonical(canonical(part(origin.x, m_there.x, to.x) + part(origin.y, m_there.y, to.y)) + part(origin.z, m_there.z, to.z));
    if (ahead <= 0) to = m_there;                    // it would go past it
    const auto speed_along = [&](float along) { return canonical(canonical(along * how_much) * top_speed()); };
    real_speed = {speed_along(way.x), speed_along(way.y), speed_along(way.z)};
    real_speed_length = canonical(std::sqrt(canonical(canonical(canonical(real_speed.x * real_speed.x) + canonical(real_speed.y * real_speed.y)) + canonical(real_speed.z * real_speed.z))));
    return to;
}

// As every navigation, but how fast an action moved it isn't asked, and near the place it is to go only as fast as it gets there in this step.
void CFleechSwarmNavigationComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_has_order) return;
    const bool was_held = m_is_held;
    const CLifeComponent* const life = life_of(*entity);
    m_is_held = (life && life->is_dead()) || (entity->way(Way::kModelUpdater) && action_has(*entity, "Ignore AI Navigation"));
    if (was_held && !m_is_held && m_mode) m_mode->released({0, 0, 0});   // FIX (A): without a mode the original reads through null
    auto* const moves = dynamic_cast<CFleechSwarmMovement*>(entity->way(Way::kMovement));
    if (m_is_held) {
        m_place = entity->place.place();
        m_how_much = 0;
        m_look = {m_look.x > 0 ? 1.0f : -1.0f, 0, 0};
        if (moves) moves->ask_to_go(&m_way, &m_look, &m_how_much);   // FIX (A): without one the original reads through null
        return;
    }
    step_modes(delta);
    if (!m_mode) return;
    m_place = m_mode->m_place;
    const Vector3 here = entity->place.place();
    const float x = canonical(m_place.x - here.x), y = canonical(m_place.y - here.y);
    const float square = canonical(canonical(x * x) + canonical(y * y)), far = canonical(std::sqrt(square)), by = canonical(1.0f / far);
    m_way = far != 0 ? Vector3{canonical(x * by), canonical(y * by), 0} : Vector3{x, y, 0};
    m_look = m_mode->m_look, m_how_much = m_mode->m_how_much;
    if (!moves) return;                              // left out: another movement, which no creature of this kind has
    const float at_most = canonical(moves->top_speed() * delta);
    if (canonical(canonical(moves->how_much * canonical(at_most * at_most)) * moves->how_much) > square) m_how_much = canonical(far / at_most);
    moves->ask_to_go_there(m_way, m_look, m_how_much, m_place);
}

CFleechSwarmEffectsComponent::CFleechSwarmEffectsComponent() {
    m_hit.m_without_reaction = true;
    m_hit.m_kinds = kFleechSwarm;
}

void CFleechSwarmEffectsComponent::begin() {
    if (m_state == State::kSucks) return;
    m_begins = true;
    enable(true);
}

float CFleechSwarmEffectsComponent::since_end() const { return m_state == State::kNone ? canonical(g_game->m_game_time - m_ended_at) : -1.0f; }

void CFleechSwarmEffectsComponent::show_on(CFXComponent& effects, bool on, bool to_end) {
    static const StringId kSwarm("swarm");
    const HeldEffect* const its = effects.effect(kSwarm);
    if (on || (to_end && its && its->m_object.particles())) effects.activate(kSwarm, on, !on);
    else effects.enable(kSwarm, false, false);
}

void CFleechSwarmEffectsComponent::show(bool on, bool to_end) const {
    const EntityLists& all = game_entities();
    for (const CEntity* const each : {all.m_first_player.get(), all.m_second_player.get()})
        if (CFXComponent* const effects = effects_of(each)) show_on(*effects, on, to_end && (on || each == all.m_player.get()));
}

void CFleechSwarmEffectsComponent::hide() const {
    static const StringId kSwarm("swarm"), kDeath("swarmdeath");
    const EntityLists& all = game_entities();
    show(false, false);
    for (const CEntity* const each : {all.m_first_player.get(), all.m_second_player.get()})
        if (CFXComponent* const effects = effects_of(each)) effects->enable(kSwarm, false, true), effects->enable(kDeath, false, true);
}

void CFleechSwarmEffectsComponent::stops_playing(CEntity* next) {
    CFXComponent* const effects = m_state == State::kSucks ? effects_of(next) : nullptr;
    if (HeldEffect* const swarm = effects ? effects->effect(StringId("swarm")) : nullptr) swarm->m_object.restart();
}

void CFleechSwarmEffectsComponent::entered(ScenarioEntities&) {
    m_state = State::kNone;
    m_ended_at = g_game->m_game_time;
    hide();
    enable(false);
    end_sounds();
}

void CFleechSwarmEffectsComponent::sound() {
    const CFleechSwarmEffectsSound& files = CFleechSwarmEffectsSound::s_tunable;
    if (!sound_is_heard(m_tear)) {                   // it stays where it began
        SoundAsked asked;
        asked.sound = file(files.tear);
        asked.volume = 1, asked.nearest = 500, asked.farthest = 1800, asked.pitch = 1, asked.fade_in = 1.5f;
        asked.stops_with_entity = true, asked.follows = false, asked.ends_far_off = false;
        m_tear = begin_loop(*entity, asked);
    }
    if (!sound_is_heard(m_pursuit)) {
        SoundAsked asked;
        asked.sound = file(files.pursuit);
        asked.volume = 0.6f, asked.nearest = 400, asked.farthest = 1500, asked.pitch = 1, asked.fade_in = 1;
        m_pursuit = begin_loop(*entity, asked);
    }
}

void CFleechSwarmEffectsComponent::end_sounds() {
    end_loop(*entity, m_tear, 0), m_tear = 0;
    end_loop(*entity, m_pursuit, 0), m_pursuit = 0;
    if (m_state == State::kSucks) end_loop(*entity, m_alarm, 0.6f), m_alarm = 0;
}

// Water ends it, and her own end.
CFleechSwarmEffectsComponent::State CFleechSwarmEffectsComponent::suck(float delta) {
    const CTunableCharClassAttackComponent& numbers = CTunableCharClassAttackComponent::s_tunable;
    CLifeComponent* const life = life_of(*entity);
    if (life) {
        m_until_next = canonical(m_until_next - delta);
        if (!(m_until_next > 0)) {
            m_hit.m_damage = numbers.fleech_swarm_default;
            m_until_next = canonical(numbers.fleech_swarm_rate + m_until_next);
            m_hit.m_by = entity;
            const bool hurt = life->hit(m_hit) == HitResult::kHurt;
            if (!hurt) {
                end_loop(*entity, m_alarm, 0.3f);
            } else if (!sound_is_heard(m_alarm)) {
                SoundAsked asked;
                asked.sound = StringId("actors/samus/damage_alarm.wav");
                asked.volume = 0.4f, asked.nearest = 1e6f, asked.farthest = 110000, asked.pitch = 1, asked.stops_with_entity = true;
                m_alarm = begin_loop(*entity, asked);
            }
        }
    }
    if (g_game->m_waters < 1 && !(life && life->is_dead())) {
        sound();
        return State::kSucks;
    }
    end_sounds();
    return State::kDies;
}

void CFleechSwarmEffectsComponent::die() {
    const CFleechSwarmEffectsSound& files = CFleechSwarmEffectsSound::s_tunable;
    show(false, true);
    sound_of(*entity, file(crt::random() % 2 ? files.death_2 : files.death_1), {.volume = 1, .near = 500, .far = 50000, .pitch = 1});
    CFXComponent* const effects = effects_of(entity);
    if (effects) m_death = effects->begin_once(StringId("actors/characters/fleechswarm/fx/swarmdeath.bcptl"));
}

void CFleechSwarmEffectsComponent::step(float delta) {
    CComponent::step(delta);
    State next = m_state;
    switch (m_state) {
        case State::kNone:
            if (std::exchange(m_begins, false)) next = State::kSucks;
            break;
        case State::kSucks: next = suck(delta); break;
        case State::kDies:
            if (m_death) m_death->set_place(entity->place.place());
            if (m_death && m_death->m_object.is_alive()) break;
            if (CFXComponent* const effects = m_death ? effects_of(entity) : nullptr) effects->give_back(*m_death);   // FIX (A): without the part the original reads through null
            m_death = nullptr;
            next = State::kNone;
            break;
    }
    if (next == m_state) return;
    m_state = next;
    switch (next) {
        case State::kNone:
            m_ended_at = g_game->m_game_time;
            hide();
            enable(false);
            break;
        case State::kSucks: show(true, false), sound(); break;
        case State::kDies: die(); break;
    }
}

CFleechSwarmEffectsComponent* leeches_on(const CEntity& her) {
    static const StringId kPart("FLEECHSWARMEFFECTS");
    return dynamic_cast<CFleechSwarmEffectsComponent*>(her.part(kPart));
}

}  // namespace msr::game
