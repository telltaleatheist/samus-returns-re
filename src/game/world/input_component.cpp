#include "game/world/input_component.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/input/input_queue.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/player_life.h"
#include "game/world/player_movement.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr size_t kMostMade = 40;                     // messages in one step
constexpr int32_t kAllTheWay = 0x3F3504F3;           // 0.7071068, at 0x002D9890 with its sign turned

// Every action by its name, and 0 for another. @ 0x002D8DA4
uint16_t action_named(const char* name) {
    static constexpr struct { const char* name; PlayerAction action; } kNames[] = {
        {"Move", PlayerAction::kMove}, {"Look", PlayerAction::kLook}, {"Fire", PlayerAction::kFire},
        {"SwitchGunMode", PlayerAction::kSwitchGunMode}, {"Jump", PlayerAction::kJump}, {"Aim", PlayerAction::kAim},
        {"Melee", PlayerAction::kMelee}, {"ActivateAbility", PlayerAction::kActivateAbility},
        {"SelectAbilityLeftRight", PlayerAction::kSelectAbilityLeftRight}, {"SelectAbilityUpDown", PlayerAction::kSelectAbilityUpDown},
        {"SwitchGun", PlayerAction::kSwitchGun}, {"AimX", PlayerAction::kAimX}, {"AimY", PlayerAction::kAimY},
        {"LoosingInputs", PlayerAction::kLoosingInputs}, {"Convert", PlayerAction::kConvert}};
    for (const auto& known : kNames)
        if (std::strcmp(name, known.name) == 0) return bit_of(known.action);
    return 0;
}

CPlayerMovement* movement_of(const CEntity& entity) { return static_cast<CPlayerMovement*>(entity.way(Way::kPlayerMovement)); }

// FIX (A): the original makes the queue here when there is none.
void listen(InputListener& listener, bool on) {
    if (!g_input_queue) return;
    if (on) g_input_queue->listen(&listener);
    else g_input_queue->stop_listening(&listener, true);
}

}  // namespace

constinit CClass CInputComponent::s_class = a_class<CInputComponent, CComponent>("CInputComponent");

// @ 0x002D8010
void CInputComponent::declare(Declare<CInputComponent>& d) {
    using C = CInputComponent;
    d.told<&C::ignore_input>("IgnoreInput", "bb");
    d.told<&C::ignore_input_for>("IgnoreInputFor", "fb");
    d.read_only<&C::is_input_ignored>("bInputIgnored");
}

CInputComponent::CInputComponent() {
    m_listener.m_inputs = 0xFFFFFFFF;
    m_listener.m_deaf_steps = 1;
}

CInputComponent::~CInputComponent() { listen(m_listener, false); }

void CInputComponent::take(const InputMessage& message, float delta, std::vector<PlayerActionMessage>& to) {
    for (const PlayerAction action : layout_in_use().actions_of(message.m_input)) {
        InputEvent event = message.m_event;
        float value = message.m_value;
        if (action == PlayerAction::kMove) {
            if ((m_ignored.to_left && value < 0) || (m_ignored.to_right && value > 0)) value = 0;
            m_x = value;
            if (value == 0) {                        // in the middle: a press is none, and what was held is let go
                if (event != InputEvent::kHeld && event != InputEvent::kReleased) continue;
                event = InputEvent::kReleased;
            }
        } else if (action == PlayerAction::kLook) {
            m_y = value;
        }
        if (to.size() < kMostMade) to.push_back({action, event, message.m_time, (m_blocked & bit_of(action)) != 0, delta, true, value});
    }
}

// Unlike other parts it doesn't keep how long the step was.
void CInputComponent::step(float delta) {
    m_x = m_y = m_length = 0;
    if (!enabled() || m_ignores_all) {
        m_listener.m_count = 0;
        return;
    }
    m_pressed = m_held = m_released = 0;
    if (m_ignored_seconds > 0) {
        m_ignored_seconds = canonical(m_ignored_seconds - delta);
        if (!crt::gt_or_nan(m_ignored_seconds, 0)) {
            ignore_nothing();
            if (CPlayerMovement* const its = movement_of(*entity)) its->input_begins();
        }
    }
    if (m_deaf_seconds > 0) {
        m_deaf_seconds = canonical(m_deaf_seconds - delta);
        if (crt::le_or_nan(m_deaf_seconds, 0)) m_deaf_seconds = 0;
    }
    find_deafness();
    if (!m_is_deaf) {
        std::vector<PlayerActionMessage> made;
        for (uint32_t i = 0; i < m_listener.m_count; ++i) take(m_listener.m_messages[i], delta, made);
        for (const PlayerActionMessage& message : made) {
            if (message.is_blocked) continue;
            for (PlayerActionListener* const hearer : m_hearers)
                if ((!hearer->m_part || hearer->m_part->enabled()) && hearer->m_messages.size() < hearer->m_most) hearer->m_messages.push_back(message);
            switch (message.event) {
                case InputEvent::kPressed: m_pressed |= bit_of(message.action); break;
                case InputEvent::kHeld: m_held |= bit_of(message.action); break;
                case InputEvent::kReleased: m_released |= bit_of(message.action); break;
            }
        }
    }
    m_listener.m_count = 0;
    m_length = canonical(std::sqrt(m_x * m_x + m_y * m_y));
    if (std::bit_cast<int32_t>(m_length) > kAllTheWay) {
        m_x = canonical(m_x / m_length);
        m_y = canonical(m_y / m_length);
        m_length = 1;
    }
}

void CInputComponent::turned_on() {
    m_deaf_seconds = 0;
    m_is_deaf = false;
    find_deafness();
    if (CPlayerMovement* const its = movement_of(*entity)) its->input_begins();
    forget_all();
    if (!cutscene_is_playing()) listen(m_listener, true);
    script::call("guicallbacks.OnInputEnabledChanged", {true});
}

// Those that do something then.
void CInputComponent::tell_input_ends() {
    if (CPlayerMovement* const its = movement_of(*entity)) its->input_ends();
    if (auto* const life = dynamic_cast<CPlayerLifeComponent*>(life_of(*entity))) life->input_ends();
}

void CInputComponent::turned_off() {
    listen(m_listener, false);
    tell_input_ends();
    script::call("guicallbacks.OnInputEnabledChanged", {false});
}

void CInputComponent::level_changed() {
    enable(false);
    enable(true);
}

void CInputComponent::hear_nothing() { listen(m_listener, false); }

void CInputComponent::hear_again() {
    if (enabled()) listen(m_listener, true);
    if (!g_game->m_first_fade.m_rectangle->m_is_fading) return;
    m_deaf_seconds = 0.1f;
    find_deafness();
}

void CInputComponent::stop_her() {
    if (CPlayerMovement* const its = movement_of(*entity)) its->stop(false);
    if (CAnimationComponent* const its = animation_of(*entity)) its->play(its->m_default, -1.0f, 1);
}

void CInputComponent::ignore_input(MemoryStream& given) {
    uint8_t ignored = 1, stops = 1;
    given.move_to(0);
    given.read(&ignored, 1);
    given.read(&stops, 1);
    ignore_all(ignored, stops);
}

void CInputComponent::ignore_all(bool on, bool stops) {
    if (stops) stop_her();
    m_ignores_all = on;
    m_deaf_seconds = 0;
    find_deafness();
}

// All her input, or what the names after the two say.
void CInputComponent::ignore_input_for(MemoryStream& given) {
    float seconds = 0;
    uint8_t stops = 1;
    given.move_to(0);
    given.read(&seconds, 4);
    given.read(&stops, 1);
    if (given.has_more()) {
        Ignored what;
        do {
            char name[MemoryStream::kText + 1];
            given.read_text(name);
            if (const uint16_t action = action_named(name)) what.actions |= action;
            else if (std::strcmp(name, "MoveRight") == 0) what.to_right = true;
            else if (std::strcmp(name, "MoveLeft") == 0) what.to_left = true;
        } while (given.has_more());
        ignore_for(seconds, what, stops);
        return;
    }
    ignore_nothing();
    ignore_all_for(seconds, stops);
}

void CInputComponent::ignore_all_for(float seconds, bool stops) {
    if (stops) stop_her();
    m_deaf_seconds = seconds;
    find_deafness();
}

void CInputComponent::ignore_for(float seconds, const Ignored& what, bool stops) {
    if (seconds > 0 && what.anything()) {
        if (stops) stop_her();
        forget_all();
    }
    if (crt::le_or_nan(seconds, 0)) return ignore_nothing();
    m_ignored_seconds = seconds;
    m_ignored = what;
}

void CInputComponent::ignore(const Ignored& what, bool stops) {
    if (what.anything()) {
        if (stops) stop_her();
        forget_all();
    }
    m_ignored_seconds = 0;
    m_ignored = what;
}

void CInputComponent::ignore_nothing() {
    m_ignored_seconds = 0;
    m_ignored = {};
}

CInputComponent* input_of(const CEntity* entity) { return entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr; }

bool CInputComponent::add(PlayerActionListener& listener) {
    if (std::find(m_hearers.begin(), m_hearers.end(), &listener) != m_hearers.end()) return false;
    m_hearers.push_back(&listener);
    return true;
}

void CInputComponent::remove(PlayerActionListener& listener) { std::erase(m_hearers, &listener); }

void CInputComponent::find_deafness() {
    const bool deaf = m_deaf_seconds > 0 || m_ignores_all || action_has(*entity, "Ignore Input");
    if (deaf != m_is_deaf) {
        m_is_deaf = deaf;
        if (deaf) tell_input_ends();
        else if (CPlayerMovement* const its = movement_of(*entity)) its->input_begins();
        if (deaf) forget_all();
    }
    if (!m_is_deaf) m_blocked = m_ignored.actions;
}

void CInputComponent::forget_all() {
    m_pressed = m_held = m_released = 0;
    for (PlayerActionListener* const hearer : m_hearers) hearer->m_messages.clear();
    ignore_nothing();
    m_blocked = 0;
}

}  // namespace msr::game
