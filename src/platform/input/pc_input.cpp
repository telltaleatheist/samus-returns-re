// SPDX-License-Identifier: MIT
// The sticks' scaling goes back to albw-native's, MIT (licenses/albw-native-MIT.txt).
#include "platform/input/pc_input.h"

#include <algorithm>
#include <cmath>

namespace msr {
namespace {

using namespace game;

constexpr float kFullAxis = 32767.0f;

// In the order of the first controls.
constexpr uint32_t kButtons[] = {kButtonA, kButtonB, kButtonX, kButtonY, kButtonL, kButtonR, kButtonZL, kButtonZR,
                                 kButtonStart, kButtonSelect, kButtonUp, kButtonDown, kButtonLeft, kButtonRight};

float axis(Sint16 value) { return std::max(-1.0f, static_cast<float>(value) / kFullAxis); }

int whole(float x) { return static_cast<int>(std::lround(x)); }

// Four directions held or not as a stick pushed all the way; a diagonal goes no farther than one of them does.
bool pushed(bool up, bool down, bool left, bool right, int16_t* x, int16_t* y) {
    const int across = int{right} - int{left}, along = int{up} - int{down};
    if (!across && !along)
        return false;
    const float far = across && along ? kFarthest / std::sqrt(2.0f) : float{kFarthest};
    *x = static_cast<int16_t>(whole(static_cast<float>(across) * far));
    *y = static_cast<int16_t>(whole(static_cast<float>(along) * far));
    return true;
}

}  // namespace

int gamepad_source(const std::string& name) {
    if (name == "lefttrigger")
        return kLeftTrigger;
    if (name == "righttrigger")
        return kRightTrigger;
    const SDL_GamepadButton button = name == "south" ? SDL_GAMEPAD_BUTTON_SOUTH : name == "east" ? SDL_GAMEPAD_BUTTON_EAST
                                     : name == "west" ? SDL_GAMEPAD_BUTTON_WEST : name == "north" ? SDL_GAMEPAD_BUTTON_NORTH
                                     : SDL_GetGamepadButtonFromString(name.c_str());
    return button == SDL_GAMEPAD_BUTTON_INVALID ? kNoSource : static_cast<int>(button);
}

void scale_stick(float x, float y, const ControlSettings& settings, int16_t* out_x, int16_t* out_y) {
    const float length = std::sqrt(x * x + y * y), dead = static_cast<float>(settings.dead_zone) / 100.0f,
                full = static_cast<float>(settings.full_at) / 100.0f;
    *out_x = *out_y = 0;
    if (length <= dead)
        return;
    const float travel = length >= full ? 1.0f : (length - dead) / (full - dead);
    *out_x = static_cast<int16_t>(whole(x / length * travel * kFarthest));
    *out_y = static_cast<int16_t>(whole(y / length * travel * kFarthest));
}

PcInput::PcInput(const ControlSettings& settings) : m_given(settings) { bind(); }

void PcInput::use(const ControlSettings& settings) {
    m_given = settings;
    bind();
    forget_taps();
    refresh();   // by the events: one who holds them back may have a button that is down
}

void PcInput::bind() {
    char guid[33] = "";
    if (!m_gamepads.empty())
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(m_gamepads.front().id), guid, sizeof guid);
    m_settings = m_given.on_gamepad(guid);
    m_is_held_for_one.fill(false);
    m_combined_by.fill(kNoSource);
    for (int i = 0; i < kControlCount; ++i) {
        m_keys_of[i].clear();
        m_sources_of[i].clear();
        m_combinations_of[i].clear();
        for (const std::string& name : m_settings.keys[i])
            if (is_key(name))
                m_keys_of[i].push_back(SDL_GetScancodeFromName(name.c_str()));
        for (const std::string& name : m_settings.buttons[i]) {
            GamepadInput input;
            if (!read_gamepad_input(name, &input))
                continue;
            if (input.held.empty()) {
                m_sources_of[i].push_back(gamepad_source(input.pressed));
            } else if (may_be_two(static_cast<Control>(i))) {
                m_combinations_of[i].push_back({gamepad_source(input.held), gamepad_source(input.pressed)});
                m_is_held_for_one[static_cast<size_t>(gamepad_source(input.held))] = true;
            }
        }
    }
}

PcInput::~PcInput() {
    for (const Gamepad& g : m_gamepads)
        SDL_CloseGamepad(g.handle);
    if (m_started)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

bool PcInput::start() {
    m_started = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (!m_started)
        return false;
    int count = 0;
    SDL_JoystickID* const ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i)
        open(ids[i]);
    SDL_free(ids);
    return true;
}

void PcInput::open(SDL_JoystickID id) {
    if (std::any_of(m_gamepads.begin(), m_gamepads.end(), [id](const Gamepad& g) { return g.id == id; }))
        return;
    SDL_Gamepad* const handle = SDL_OpenGamepad(id);
    if (!handle)
        return;
    m_gamepads.push_back({id, handle});
    if (m_gamepads.size() == 1)
        read_gamepad();
}

void PcInput::close(SDL_JoystickID id) {
    const auto at = std::find_if(m_gamepads.begin(), m_gamepads.end(), [id](const Gamepad& g) { return g.id == id; });
    if (at == m_gamepads.end())
        return;
    const bool played = at == m_gamepads.begin();
    SDL_CloseGamepad(at->handle);
    m_gamepads.erase(at);
    if (played)
        read_gamepad();
}

void PcInput::read_gamepad() {
    bind();
    m_source_down.fill(false);
    m_in_combination.fill(false);
    m_axes.fill(0.0f);
    if (!m_gamepads.empty()) {
        SDL_Gamepad* const g = m_gamepads.front().handle;
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
            m_source_down[i] = SDL_GetGamepadButton(g, static_cast<SDL_GamepadButton>(i));
        for (int i = 0; i < 4; ++i)
            m_axes[i] = axis(SDL_GetGamepadAxis(g, static_cast<SDL_GamepadAxis>(SDL_GAMEPAD_AXIS_LEFTX + i)));
        const float least = static_cast<float>(m_settings.trigger) / 100.0f;
        m_source_down[kLeftTrigger] = axis(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) >= least;
        m_source_down[kRightTrigger] = axis(SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) >= least;
    }
    forget_taps();
    refresh();
}

void PcInput::forget_taps() { m_no_tap = m_source_down; }

bool PcInput::works(int source, int control) const {
    if (source == m_tapped)
        return true;
    return m_source_down[source] && !m_in_combination[source] && !(m_is_held_for_one[source] && kControls[control].waits);
}

void PcInput::set_source(int source, bool down) {
    if (m_source_down[source] == down)
        return;
    if (down) {
        int held = kNoSource;   // of several that are held, the one pressed last
        for (const std::vector<Combination>& all : m_combinations_of)
            for (const Combination& each : all)
                if (each.pressed == source && m_source_down[each.held] && !m_in_combination[each.held] && (held == kNoSource || m_pressed_as[each.held] > m_pressed_as[held]))
                    held = each.held;
        for (int i = 0; held != kNoSource && i < kControlCount; ++i)
            for (const Combination& each : m_combinations_of[i])
                if (each.held == held && each.pressed == source)
                    m_combined_by[i] = source;
        m_in_combination[source] = held != kNoSource;
        if (held != kNoSource)
            m_no_tap[held] = true;
        m_no_tap[source] = false;
        m_pressed_as[source] = ++m_presses;
    } else {
        // SDL lets go of all that is down on a gamepad that is pulled out, before it says that it is gone.
        const bool is_there = !m_gamepads.empty() && SDL_GamepadConnected(m_gamepads.front().handle);
        if (is_there && m_is_held_for_one[source] && !m_in_combination[source] && !m_no_tap[source]) {
            m_tapped = source;
            refresh();
            m_tapped = kNoSource;
        }
        std::replace(m_combined_by.begin(), m_combined_by.end(), source, kNoSource);
        m_in_combination[source] = false;
    }
    m_source_down[source] = down;
    refresh();
}

void PcInput::hear_before_focus() {
    m_until_focus = !SDL_GetKeyboardFocus();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, m_until_focus ? "1" : "0");
}

void PcInput::refresh() {
    for (int i = 0; i < kControlCount; ++i)
        m_controls[i].set(m_combined_by[i] != kNoSource ||
                          std::any_of(m_keys_of[i].begin(), m_keys_of[i].end(), [this](SDL_Scancode k) { return m_key_down[k]; }) ||
                          std::any_of(m_sources_of[i].begin(), m_sources_of[i].end(), [this, i](int s) { return works(s, i); }));
}

// One event at a time, so that a press and its release between two steps are both seen.
void PcInput::handle_event(const SDL_Event& event) {
    const auto plays = [this](SDL_JoystickID id) { return !m_gamepads.empty() && m_gamepads.front().id == id; };
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (event.key.scancode < SDL_SCANCODE_COUNT) {
                m_key_down[event.key.scancode] = event.key.down;
                refresh();
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            if (std::exchange(m_until_focus, false)) SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: forget_taps(); break;   // SDL still tells what is let go
        case SDL_EVENT_GAMEPAD_ADDED: open(event.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: close(event.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (plays(event.gbutton.which) && event.gbutton.button < SDL_GAMEPAD_BUTTON_COUNT)
                set_source(event.gbutton.button, event.gbutton.down);
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            if (!plays(event.gaxis.which))
                break;
            const float value = axis(event.gaxis.value);
            if (event.gaxis.axis <= SDL_GAMEPAD_AXIS_RIGHTY) {
                m_axes[event.gaxis.axis] = value;
            } else if (event.gaxis.axis <= SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
                const int trigger = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? kLeftTrigger : kRightTrigger;
                set_source(trigger, value >= static_cast<float>(m_settings.trigger) / 100.0f);
            }
            break;
        }
        default: break;
    }
}

void PcInput::touch(bool down, float x, float y) {
    m_pen.set(down);
    if (!down)
        return;   // a tap is shown where it was
    m_pen_x = static_cast<uint16_t>(whole(std::clamp(x, 0.0f, 319.0f)));
    m_pen_y = static_cast<uint16_t>(whole(std::clamp(y, 0.0f, 239.0f)));
}

// FIX (B): the original looks at the console's newest reading only, and misses a press shorter than a step.
void PcInput::step() {
    const std::array<bool, kControlCount> before = m_held;
    m_shown_before = m_shown;
    for (int i = 0; i < kControlCount; ++i) {
        m_held[i] = m_controls[i].step();
        m_withheld[i] = m_withheld[i] && m_held[i];
        m_kept[i] = m_kept[i] && m_held[i];
    }
    m_map_pressed = m_held[kMap] && !before[kMap];
    m_cancel_pressed = m_held[kB] && !before[kB];
    show();
    const bool touched = m_pen.step();
    m_touch = touched ? TouchSample{m_pen_x, m_pen_y, true} : TouchSample{};
}

void PcInput::game_waits() {
    for (int i = 0; i < kControlCount; ++i)
        m_kept[i] = m_shown_before[i] && m_held[i];
}

void PcInput::game_goes_on() {
    for (int i = 0; i < kControlCount; ++i)
        if (i < kCircleUp || i > kSecondRight)   // the sticks may go on at once
            m_withheld[i] = m_held[i] && !m_kept[i];
    forget_taps();
    show();
}

void PcInput::show() {
    for (int i = 0; i < kControlCount; ++i)
        m_shown[i] = m_held[i] && !m_withheld[i];
    const std::array<bool, kControlCount>& held = m_shown;
    m_pad = {.connected = true};
    for (size_t i = 0; i < std::size(kButtons); ++i)
        m_pad.held |= held[i] ? kButtons[i] : 0;
    const int circle = m_settings.circle_pad == "right" ? 2 : 0, second = 2 - circle;   // SDL's y goes down
    if (!pushed(held[kCircleUp], held[kCircleDown], held[kCircleLeft], held[kCircleRight], &m_pad.x, &m_pad.y))
        scale_stick(m_axes[circle], -m_axes[circle + 1], m_settings, &m_pad.x, &m_pad.y);
    if (!pushed(held[kSecondUp], held[kSecondDown], held[kSecondLeft], held[kSecondRight], &m_pad.second_x, &m_pad.second_y))
        scale_stick(m_axes[second], -m_axes[second + 1], m_settings, &m_pad.second_x, &m_pad.second_y);
}

bool PcInput::newest_pad(PadSample* sample) {
    *sample = m_pad;
    return true;
}

bool PcInput::newest_pad_with_second_stick(PadSample* sample) {
    return newest_pad(sample);
}

bool PcInput::newest_touch(TouchSample* sample) {
    *sample = m_touch;
    return true;
}

}  // namespace msr
