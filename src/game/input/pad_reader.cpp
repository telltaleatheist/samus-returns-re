#include "game/input/pad_reader.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/arm_int.h"

namespace msr::game {

InputSource* g_input_source = nullptr;

namespace {

constexpr int kFullTravel = 145;     // 0x00426DA8 and beside: no limit is above it
constexpr uint32_t kUnusedBit = 1u << 13;

int32_t wrapped(uint32_t x) { return std::bit_cast<int32_t>(x); }
int16_t low_half(int32_t x) { return static_cast<int16_t>(x); }

int32_t divide(int32_t a, int32_t b) { return crt::divide(a, b).quotient; }

int32_t multiply(int32_t a, int32_t b) { return wrapped(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

// 128 times the square root of a stick's squared length, in whole numbers.
int32_t root_128(int32_t squared) {
    const int32_t scaled = wrapped(static_cast<uint32_t>(squared) << 14);
    if (scaled <= 0)
        return 0;
    int32_t guess = 1;
    for (int32_t rest = scaled; rest > guess; rest >>= 1)
        guess = wrapped(static_cast<uint32_t>(guess) << 1);
    int32_t root;
    do {
        root = guess;
        guess = wrapped(static_cast<uint32_t>(divide(scaled, root)) + static_cast<uint32_t>(root)) >> 1;
    } while (guess < root);
    return root;
}

void note_changes(uint32_t held, uint32_t last, uint32_t* pressed, uint32_t* released) {
    *pressed = held & ~last;
    *released = last & ~held;
}

}  // namespace

void clamp_in_circle(int16_t* x, int16_t* y, int least, int most) {
    const int32_t squared = *x * *x + *y * *y;
    if (squared <= least * least) {
        *x = *y = 0;
        return;
    }
    const int32_t root = root_128(squared);
    const int32_t length = most * most <= squared ? (most - least) * 128 : root - least * 128;
    *x = low_half(divide(multiply(*x, length), root));
    *y = low_half(divide(multiply(*y, length), root));
}

void clamp_in_cross(int16_t* x, int16_t* y, int least, int most) {
    const auto past = [least](int v) { return v < 0 ? (-v > least ? v + least : 0) : v > least ? v - least : 0; };
    int32_t a = past(*x), b = past(*y);
    const int32_t travel = most - least, squared = a * a + b * b;
    if (travel * travel <= squared) {
        const int32_t root = root_128(squared);
        a = low_half(divide(multiply(a, travel * 128), root));
        b = low_half(divide(multiply(b, travel * 128), root));
    }
    *x = low_half(a);
    *y = low_half(b);
}

// The dead zone is a square of 36 with its corners cut at 40 (0x0042B394 to 0x0042B3A0). `least` isn't looked at.
void clamp_in_square(int16_t* x, int16_t* y, int /*least*/, int most) {
    const float squared = static_cast<float>(*x * *x + *y * *y), fx = *x, fy = *y;
    if (squared != 0.0f) {
        float edge_x, edge_y;
        if (*x * *x > *y * *y) {
            edge_x = *x < 0 ? -36.0f : 36.0f;
            edge_y = edge_x * fy / fx;
        } else {
            edge_y = *y < 0 ? -36.0f : 36.0f;
            edge_x = edge_y * fx / fy;
        }
        const float edge_y_squared = edge_y * edge_y, edge_x_squared = edge_x * edge_x;
        const float edge = std::min(edge_y_squared + edge_x_squared, 1600.0f);
        if (squared >= edge) {
            const float travel = static_cast<float>(most - 40), length = std::sqrt(squared), dead = std::sqrt(edge);
            if (squared >= static_cast<float>(most * most)) {
                *x = low_half(crt::to_s32(fx * travel / length));
                *y = low_half(crt::to_s32(fy * travel / length));
            } else {
                const float past = length - dead, whole = (static_cast<float>(most) - dead) * length;
                *x = low_half(crt::to_s32(fx * travel * past / whole));
                *y = low_half(crt::to_s32(fy * travel * past / whole));
            }
            return;
        }
    }
    *x = *y = 0;
}

void StickClamp::set_range(int least, int most) {
    const int16_t limit = low_half(std::min(most, kFullTravel));
    if (m_shape == kCircle) {
        m_circle_least = low_half(std::max(least, 40));
        m_circle_most = limit;
    } else if (m_shape == kCross) {
        m_cross_least = low_half(std::max(least, 36));
        m_cross_most = limit;
    } else {
        m_square_most = limit;
    }
}

void StickClamp::keep_in_bounds() {
    m_circle_least = std::max<int16_t>(m_circle_least, 40);
    m_cross_least = std::max<int16_t>(m_cross_least, 36);
    m_circle_most = std::min<int16_t>(m_circle_most, kFullTravel);
    m_cross_most = std::min<int16_t>(m_cross_most, kFullTravel);
    m_square_most = std::min<int16_t>(m_square_most, kFullTravel);
}

void StickClamp::apply(int16_t* x, int16_t* y) const {
    if (m_shape == kCircle)
        clamp_in_circle(x, y, m_circle_least, m_circle_most);
    else if (m_shape == kCross)
        clamp_in_cross(x, y, m_cross_least, m_cross_most);
    else if (m_shape == kSquareInCircle)
        clamp_in_square(x, y, m_square_least, m_square_most);
}

float StickClamp::fraction(int position) const {
    // FIX (A): for a shape that isn't one, the original divides by what a register was left with.
    const int travel = m_shape == kCircle ? low_half(m_circle_most - m_circle_least)
                       : m_shape == kCross ? low_half(m_cross_most - m_cross_least) : 105;
    if (position == 0)
        return 0.0f;
    return position < travel ? static_cast<float>(position) / static_cast<float>(travel) : 1.0f;
}

void merge_select_into_start(uint32_t* held, uint32_t* pressed, uint32_t* released) {
    const auto merged = [now = *held](uint32_t changed) {
        const bool select = changed & kButtonSelect, start = changed & kButtonStart;
        const bool counts = (select && start) || (select && !(now & kButtonStart)) || (start && !(now & kButtonSelect));
        return (changed & ~(kButtonSelect | kButtonStart)) | (counts ? kButtonStart : 0u);
    };
    *pressed = merged(*pressed);
    *released = merged(*released);
    if (*held & kButtonSelect)
        *held = (*held & ~kButtonSelect) | kButtonStart;
}

bool PadReader::read(PadStatus* status) {
    // Nothing at all while the second stick's channel answers: ExtraPadReader reads both sticks then.
    if (g_input_source->second_stick_answers())
        return false;
    m_clamp.keep_in_bounds();
    PadSample sample;
    if (!g_input_source->newest_pad(&sample))
        return false;
    status->m_held = sample.held;
    status->m_x = sample.x;
    status->m_y = sample.y;
    m_clamp.apply(&status->m_x, &status->m_y);
    if (m_first) {
        m_last_held = status->m_held;
        m_first = 0;
    }
    status->m_held &= ~kUnusedBit;
    note_changes(status->m_held, m_last_held, &status->m_pressed, &status->m_released);
    if (g_input_source->is_withheld())
        *status = {};
    m_last_held = status->m_held;
    merge_select_into_start(&status->m_held, &status->m_pressed, &status->m_released);
    return true;
}

bool ExtraPadReader::read(ExtraPadStatus* status) {
    if (!g_input_source->second_stick_answers()) {
        PadStatus plain;
        if (!m_plain.read(&plain))
            return false;
        *status = {};
        status->m_x = plain.m_x;
        status->m_y = plain.m_y;
        status->m_held = plain.m_held;
        note_changes(plain.m_held, m_last_held, &status->m_pressed, &status->m_released);
        m_last_held = plain.m_held;
        return true;
    }
    m_second_clamp.keep_in_bounds();
    m_clamp.keep_in_bounds();
    PadSample sample;
    const bool fresh = g_input_source->newest_pad_with_second_stick(&sample);
    if (fresh) {
        status->m_x = sample.x;
        status->m_y = sample.y;
        status->m_second_x = sample.second_x;
        status->m_second_y = sample.second_y;
        status->m_held = sample.held;
        status->m_battery = sample.battery;
        status->m_connected = sample.connected;
    }
    // Without a new reading, the last one goes through all of this again, its sticks clamped once more.
    if (m_first) {
        m_last_held = status->m_held;
        m_first = 0;
    }
    status->m_held &= ~kUnusedBit;
    note_changes(status->m_held, m_last_held, &status->m_pressed, &status->m_released);
    if (g_input_source->is_withheld()) {   // the second stick is left as it is
        status->m_held = status->m_pressed = status->m_released = 0;
        status->m_x = status->m_y = 0;
    }
    m_last_held = status->m_held;
    merge_select_into_start(&status->m_held, &status->m_pressed, &status->m_released);
    m_second_clamp.apply(&status->m_second_x, &status->m_second_y);
    m_clamp.apply(&status->m_x, &status->m_y);
    return fresh;
}

void ExtraPadReader::set_shape(StickClamp::Shape shape) {
    m_clamp.m_shape = shape;
    m_plain.m_clamp.m_shape = shape;
}

void ExtraPadReader::set_range(int least, int most) {
    m_clamp.set_range(least, most);
    m_plain.set_range(least, most);
}

}  // namespace msr::game
