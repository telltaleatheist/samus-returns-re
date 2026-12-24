#include "game/input/pad_device.h"

#include <cmath>
#include <initializer_list>

namespace msr::game {
namespace {

constexpr float kDeadZone = 0x1.ae147ap-3f;     // 0.21, at 0x00523704, 0x005CD800 and 0x005CD890
constexpr uint32_t kAnyButton = 0x1FFB;         // at 0x005CD158 and 0x005CD634
constexpr int64_t kFirstAxis = 1 << 20;         // 0x005CCD04: below it an input is only down or not

bool past_dead_zone(float x) { return std::fabs(x) >= kDeadZone; }
bool moved(float x) { return std::fabs(x) > 0.0f; }
float beyond_dead_zone(float x) { return x > -kDeadZone && x < kDeadZone ? 0.0f : x; }

}  // namespace

// Opening the second stick's channel is the PC side's affair; the original tries twice, 1 s apart, and goes on without it.
void PadDevice::start() {
    m_has_second_stick = g_input_source->has_second_stick();
    if (!m_has_second_stick)
        return;
    for (ExtraPadReader* reader : {&m_extra_reader, &m_extra_full_reader}) {
        reader->set_shape(StickClamp::kCircle);
        reader->set_range(0, 145);
        reader->m_second_clamp.m_shape = StickClamp::kCircle;
        reader->m_second_clamp.set_range(0, 145);
    }
}

void PadDevice::step() {
    m_stick_last = m_stick;
    m_stick_full_last = m_stick_full;
    m_second_last = m_second;
    m_second_full_last = m_second_full;
    if (m_has_second_stick) {
        const ExtraPadStatus& s = m_extra_status;
        m_extra_reader.read(&m_extra_status);
        m_extra_full_reader.read(&m_extra_status);
        const ExtraPadReader &reader = m_extra_reader, &full = m_extra_full_reader;
        m_second = {past_dead_zone(reader.second_fraction(s.m_second_x)), past_dead_zone(reader.second_fraction(s.m_second_y))};
        m_second_full = {moved(full.second_fraction(s.m_second_x)), moved(full.second_fraction(s.m_second_y))};
        m_stick = {past_dead_zone(reader.fraction(s.m_x)), past_dead_zone(reader.fraction(s.m_y))};
        m_stick_full = {moved(full.fraction(s.m_x)), moved(full.fraction(s.m_y))};
    } else {
        const PadStatus& s = m_status;
        m_reader.read(&m_status);
        m_full_reader.read(&m_status);
        m_stick = {past_dead_zone(m_reader.fraction(s.m_x)), past_dead_zone(m_reader.fraction(s.m_y))};
        m_stick_full = {moved(m_full_reader.fraction(s.m_x)), moved(m_full_reader.fraction(s.m_y))};
    }
}

uint32_t buttons_of(uint64_t input) {
    switch (input) {
        case kInputA: case kInputB: case kInputSelect: case kInputStart: case kInputRight: case kInputLeft:
        case kInputUp: case kInputDown: case kInputR: case kInputL: case kInputX: case kInputY:
            return static_cast<uint32_t>(input);
        case kInputZR: return kButtonZR;
        case kInputZL: return kButtonZL;
        default: return 0;
    }
}

bool PadDevice::is_held(uint64_t input) const {
    switch (input) {
        case kInputStickX: return m_stick.x;
        case kInputStickY: return m_stick.y;
        case kInputSecondX: return m_second.x;
        case kInputSecondY: return m_second.y;
        case kInputStickXFull: return m_stick_full.x;
        case kInputStickYFull: return m_stick_full.y;
        case kInputSecondXFull: return m_second_full.x;
        case kInputSecondYFull: return m_second_full.y;
        case kInputCrossX: return held() & (kButtonLeft | kButtonRight);
        case kInputCrossY: return held() & (kButtonUp | kButtonDown);
        case kInputAny: return held() & kAnyButton;
        default: return held() & buttons_of(input);
    }
}

bool PadDevice::was_pressed(uint64_t input) const {
    switch (input) {
        case kInputStickX: return !m_stick_last.x && m_stick.x;
        case kInputStickY: return !m_stick_last.y && m_stick.y;
        case kInputSecondX: return !m_second_last.x && m_second.x;
        case kInputSecondY: return !m_second_last.y && m_second.y;
        case kInputStickXFull: return !m_stick_full_last.x && m_stick_full.x;
        case kInputStickYFull: return !m_stick_full_last.y && m_stick_full.y;
        case kInputSecondXFull: return !m_second_full_last.x && m_second_full.x;
        case kInputSecondYFull: return !m_second_full_last.y && m_second_full.y;
        case kInputCrossX: return pressed() & (kButtonLeft | kButtonRight);
        case kInputCrossY: return pressed() & (kButtonUp | kButtonDown);
        case kInputAny: return pressed() & kAnyButton;
        default: return pressed() & buttons_of(input);
    }
}

// Two slips of the original's are kept: the second stick is let go when the first one is, and the D-pad's axes only when
// both of their buttons are let go in the same step.
bool PadDevice::was_released(uint64_t input) const {
    switch (input) {
        case kInputStickX: case kInputSecondX: return m_stick_last.x && !m_stick.x;
        case kInputStickY: case kInputSecondY: return m_stick_last.y && !m_stick.y;
        case kInputStickXFull: case kInputSecondXFull: return m_stick_full_last.x && !m_stick_full.x;
        case kInputStickYFull: case kInputSecondYFull: return m_stick_full_last.y && !m_stick_full.y;
        case kInputCrossX: return (released() & kButtonLeft) && (released() & kButtonRight);
        case kInputCrossY: return (released() & kButtonUp) && (released() & kButtonDown);
        default: return released() & buttons_of(input);
    }
}

// kInputSecondYFull is negative, so it counts as a button here, and its value is 1 or 0: a slip of the original's, kept.
float PadDevice::value(uint64_t input) const {
    if (static_cast<int64_t>(input) < kFirstAxis)
        return is_held(input) ? 1.0f : 0.0f;
    float x = 0.0f, y = 0.0f;
    switch (input) {
        case kInputStickX: stick(&x, &y); return x;
        case kInputStickY: stick(&x, &y); return y;
        case kInputSecondX: second_stick(&x, &y); return x;
        case kInputSecondY: second_stick(&x, &y); return y;
        case kInputStickXFull: stick_full(&x, &y); return x;
        case kInputStickYFull: stick_full(&x, &y); return y;
        case kInputSecondXFull: second_stick_full(&x, &y); return x;
        case kInputCrossX: return held() & kButtonRight ? 1.0f : held() & kButtonLeft ? -1.0f : 0.0f;
        case kInputCrossY: return held() & kButtonUp ? 1.0f : held() & kButtonDown ? -1.0f : 0.0f;
        default: return 0.0f;   // ZL and ZR too
    }
}

void PadDevice::stick(float* x, float* y) const {
    *x = beyond_dead_zone(m_has_second_stick ? m_extra_reader.fraction(m_extra_status.m_x) : m_reader.fraction(m_status.m_x));
    *y = beyond_dead_zone(m_has_second_stick ? m_extra_reader.fraction(m_extra_status.m_y) : m_reader.fraction(m_status.m_y));
}

void PadDevice::second_stick(float* x, float* y) const {
    if (!m_has_second_stick)
        return;
    *x = beyond_dead_zone(m_extra_reader.second_fraction(m_extra_status.m_second_x));
    *y = beyond_dead_zone(m_extra_reader.second_fraction(m_extra_status.m_second_y));
}

void PadDevice::stick_full(float* x, float* y) const {
    *x = m_has_second_stick ? m_extra_full_reader.fraction(m_extra_status.m_x) : m_full_reader.fraction(m_status.m_x);
    *y = m_has_second_stick ? m_extra_full_reader.fraction(m_extra_status.m_y) : m_full_reader.fraction(m_status.m_y);
}

void PadDevice::second_stick_full(float* x, float* y) const {
    if (!m_has_second_stick)
        return;
    *x = m_extra_full_reader.second_fraction(m_extra_status.m_second_x);
    *y = m_extra_full_reader.second_fraction(m_extra_status.m_second_y);
}

// Left out: a call when it is turned off, to a function that is empty in this device (0x0052339C).
void PadDevice::set_enabled(bool enabled) {
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    if (enabled)
        m_flag_24 = false;
}

}  // namespace msr::game
