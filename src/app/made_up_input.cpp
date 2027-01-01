#include "app/made_up_input.h"

#include <algorithm>
#include <charconv>

namespace msr {

namespace {

template <class Number>
bool read_number(const std::string& text, Number* number) {
    const char* const end = text.data() + text.size();
    const auto [stopped, error] = std::from_chars(text.data(), end, *number);
    return error == std::errc() && stopped == end;
}

bool read_press(const std::string& text, MadeUpPress* press) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos || !read_number(text.substr(0, colon), &press->frame) || !press->frame)
        return false;
    const std::string what = text.substr(colon + 1);
    if (what.starts_with("touch=")) {
        const size_t by = what.find('x');
        unsigned x = 0, y = 0;
        if (by == std::string::npos || !read_number(what.substr(6, by - 6), &x) || !read_number(what.substr(by + 1), &y) || x >= 320 || y >= 240)
            return false;
        press->control = MadeUpPress::kTouch;
        press->x = static_cast<float>(x);
        press->y = static_cast<float>(y);
        return true;
    }
    const auto at = std::find_if(kControls.begin(), kControls.begin() + kCircleUp, [&](const ControlDefault& c) { return what == c.name; });
    press->control = static_cast<int>(at - kControls.begin());
    return press->control != kCircleUp;
}

}  // namespace

bool read_presses(const std::string& text, std::vector<MadeUpPress>* presses, std::string* wrong) {
    for (size_t from = 0; from <= text.size();) {
        const size_t comma = std::min(text.find(',', from), text.size());
        *wrong = text.substr(from, comma - from);
        MadeUpPress press{};
        if (!read_press(*wrong, &press))
            return false;
        presses->push_back(press);
        from = comma + 1;
    }
    return true;
}

MadeUpInput::~MadeUpInput() {
    if (m_joystick)
        SDL_CloseJoystick(m_joystick);
    if (m_id)
        SDL_DetachVirtualJoystick(m_id);
}

void MadeUpInput::only_made_up_gamepads() {
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_IOKIT, "0");   // the Mac's own, which takes what the two leave
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");   // a picture's hidden window never has the keyboard
}

bool MadeUpInput::start(const ControlSettings& settings) {
    for (const MadeUpPress& press : m_presses) {
        Sources sources;
        if (press.control != MadeUpPress::kTouch)
            for (const std::string& name : settings.buttons[static_cast<size_t>(press.control)])
                if (GamepadInput input; sources.pressed == kNoSource && read_gamepad_input(name, &input))
                    sources = {input.held.empty() ? kNoSource : gamepad_source(input.held), gamepad_source(input.pressed)};
        if (press.control != MadeUpPress::kTouch && sources.pressed == kNoSource)
            return SDL_SetError("no gamepad button is set for %s", kControls[static_cast<size_t>(press.control)].name);
        m_sources.push_back(sources);
    }
    SDL_VirtualJoystickDesc what;
    SDL_INIT_INTERFACE(&what);
    what.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    what.naxes = SDL_GAMEPAD_AXIS_COUNT;
    what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    m_id = SDL_AttachVirtualJoystick(&what);
    m_joystick = m_id ? SDL_OpenJoystick(m_id) : nullptr;
    if (!m_joystick)
        return false;
    press(kLeftTrigger, false);
    press(kRightTrigger, false);
    return true;
}

void MadeUpInput::press(int source, bool down) {
    if (source < SDL_GAMEPAD_BUTTON_COUNT)
        SDL_SetJoystickVirtualButton(m_joystick, source, down);
    else
        SDL_SetJoystickVirtualAxis(m_joystick, source == kLeftTrigger ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                   down ? SDL_JOYSTICK_AXIS_MAX : SDL_JOYSTICK_AXIS_MIN);
}

void MadeUpInput::step(uint32_t frame, PcInput& input) {
    for (const bool down : {false, true})   // first what is over
        for (size_t i = 0; i < m_presses.size(); ++i) {
            const MadeUpPress& one = m_presses[i];
            if (frame != one.frame + (down ? 0 : 1))
                continue;
            if (one.control == MadeUpPress::kTouch) {
                input.touch(down, one.x, one.y);
                continue;
            }
            const auto [held, pressed] = m_sources[i];
            if (held != kNoSource) {   // the one to hold is the first down and the last let go
                press(down ? held : pressed, down);
                SDL_UpdateJoysticks();
            }
            press(held != kNoSource && !down ? held : pressed, down);
        }
    SDL_UpdateJoysticks();
}

}  // namespace msr
