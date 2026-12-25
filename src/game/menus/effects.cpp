#include "game/menus/effects.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/easing.h"
#include "game/math/interpolate.h"
#include "game/menus/display_object.h"
#include "game/menus/menu_calls.h"
#include "game/menus/widget_requests.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kAlmostNothing = 0x1p-23f;

bool is_whole(float way) { return std::bit_cast<int32_t>(way) >= 0x3F800000; }   // 1 or more, by its bits

// The angle that is a whole turn or none from `from` and nearest to `to`. @ 0x00243924
float nearest_turn(float from, float to) {
    constexpr float kTurn = 0x1.921fb6p+2f;
    const float more = canonical(from + kTurn), less = canonical(from - kTurn);
    const float as_it_is = std::fabs(to - from), by_more = std::fabs(to - more), by_less = std::fabs(to - less);
    if (by_less < as_it_is && by_less < by_more) return less;
    if (by_more < as_it_is && by_more < by_less) return more;
    return from;
}

}  // namespace

const StringId BlinkEffect::kName{"BlinkFX"};
const StringId FadeEffect::kName{"FadeFX"};
const StringId MoveEffect::kName{"TransformInterpFX"};
const StringId ShakeEffect::kName{"ShakeFX"};

BlinkEffect::~BlinkEffect() = default;
FadeEffect::~FadeEffect() = default;
MoveEffect::~MoveEffect() = default;
ShakeEffect::~ShakeEffect() = default;
const StringId& BlinkEffect::name() const { return kName; }
const StringId& FadeEffect::name() const { return kName; }
const StringId& MoveEffect::name() const { return kName; }
const StringId& ShakeEffect::name() const { return kName; }
bool BlinkEffect::is_over() const { return m_period < 0.0f; }
bool FadeEffect::is_over() const { return m_length < 0.0f; }
bool MoveEffect::is_over() const { return !m_is_running; }
bool ShakeEffect::is_over() const { return !*m_curve.c_str(); }

void BlinkEffect::set_period(float period) {
    if (period > 0.0f && m_period <= 0.0f) m_is_new = true;
    m_period = period;
}

void BlinkEffect::step(float seconds) {
    if (m_is_new) {
        m_time = 0;
        m_widgets_color = m_widget->m_own.m_color;
        m_is_new = false;
    }
    if (m_seconds_left > 0.0f) {
        m_seconds_left = canonical(m_seconds_left - seconds);
        if (m_seconds_left <= 0.0f) {
            m_period = -1;
            m_widget->set_color(m_widgets_color);
        }
    }
    if (m_period > 0.0f) {
        m_time = canonical(std::fmod(m_time + seconds, m_period));
        const float at = canonical(m_time / m_period);
        const float way = std::bit_cast<int32_t>(at) < 0x3F000000 ? at * 2.0f : 1.0f - (at - 0.5f) * 2.0f;
        Color color = between(m_widgets_color, m_color, canonical(way));
        if (m_color.r < 0.0f) color.r = m_widgets_color.r;
        if (m_color.g < 0.0f) color.g = m_widgets_color.g;
        if (m_color.b < 0.0f) color.b = m_widgets_color.b;
        m_widget->set_color(color);
    }
}

void FadeEffect::step(float seconds) {
    if (m_is_new) {
        m_from = m_widget->m_own.m_color;
        m_time = 0;
        m_is_new = false;
    }
    if (!(m_length > 0.0f)) return;
    m_time = canonical(m_time + seconds);
    float way = canonical(m_time / m_length);
    if (way <= 0.0f)
        way = 0;
    else if (way >= 1.0f)
        way = 1;
    m_widget->set_color(between(m_from, m_to, way));
    if (m_time > m_length - kAlmostNothing) {
        m_time = 0;
        m_length = -1;
    }
}

void MoveEffect::start(float seconds, const Look& from, const Look& to, uint16_t curve, uint32_t what, Edge across, Edge down) {
    m_from = from;
    m_to = to;
    m_length = seconds;
    m_curve = curve;
    m_what = what;
    m_time = 0;
    m_across = across;
    m_down = down;
    m_is_running = true;
}

void MoveEffect::start(float seconds, const Look& to, uint16_t curve, uint32_t what, Edge across, Edge down) {
    start(seconds, m_widget->m_own, to, curve, what, across, down);
}

void MoveEffect::step(float seconds) {
    if (!m_is_running) return;
    m_time = canonical(m_time + seconds);
    float way = 1;
    if (m_length > 0.0f) {
        const float part = canonical(m_time / m_length);
        if (crt::ge_or_nan(1.0f, part)) way = part;
    }
    if (m_curve == kSlowingDown) way = canonical(1.0f - (1.0f - way) * (1.0f - way));
    const auto on_the_way = [way](const Vector2& a, const Vector2& b) {
        if (is_whole(way)) return b;
        const float left = 1.0f - way;
        return Vector2{canonical(a.x * left + b.x * way), canonical(a.y * left + b.y * way)};
    };
    if (m_what & kPlaceChanged)
        m_widget->set_position(on_the_way(m_from.place_of_edge(m_across, m_down), m_to.place_of_edge(m_across, m_down)),
                               m_across, m_down);
    if (m_what & kAngleChanged) {
        m_widget->m_own.m_angle = interpolate(nearest_turn(m_from.m_angle, m_to.m_angle), m_to.m_angle, way);
        m_widget->changed(kAngleChanged);
    }
    if (m_what & kDepthChanged) {
        m_widget->m_own.m_depth = interpolate(m_from.m_depth, m_to.m_depth, way);
        m_widget->changed(kDepthChanged);
    }
    if (m_what & kScaleChanged) m_widget->set_scale(on_the_way(m_from.m_scale, m_to.m_scale));
    if (m_time >= m_length - kAlmostNothing) m_is_running = false;
}

void ShakeEffect::step(float seconds) {
    if (is_over()) return;
    m_time = canonical(m_time + seconds);
    if (m_time >= m_length) {
        m_curve.set("");
        m_widget->set_position(m_from, Edge::kOrigin, Edge::kOrigin);
        return;
    }
    float way = canonical(m_time / m_length);
    if (way <= 0.0f)
        way = 0;
    else if (way >= 1.0f)
        way = 1;
    const float by = canonical(follow_curve(way, m_curve.c_str()) * m_strength);
    // to whole pixels of the lower screen, on the upper one too
    const Vector2 screen = lower_screen();
    const auto rounded = [](float at, float pixels) { return canonical(std::floor(0.5f + at * pixels) * (1.0f / pixels)); };
    m_widget->set_position({rounded(canonical(m_from.x - by), screen.x), rounded(canonical(m_from.y - by), screen.y)},
                           Edge::kOrigin, Edge::kOrigin);
}

// --- a widget's own ---

Effect* CDisplayObject::effect(const StringId& name) {
    for (uint32_t i = 0; i < m_effect_count; ++i)
        if (effect_at(i)->name() == name) return effect_at(i);
    return nullptr;
}

template <class T> T& CDisplayObject::effect() {
    if (Effect* const there = effect(T::kName)) return static_cast<T&>(*there);
    T* const made = new T(*this);
    keep(*made);
    return *made;
}

BlinkEffect& CDisplayObject::blink() { return effect<BlinkEffect>(); }
FadeEffect& CDisplayObject::fade() { return effect<FadeEffect>(); }
MoveEffect& CDisplayObject::move() { return effect<MoveEffect>(); }

void CDisplayObject::list_for_redraw() {
    if (!m_is_on_redraw_list) redraw_later(*this);
}

void CDisplayObject::start_blinking(const Color& color, float seconds, float period, bool at_once) {
    BlinkEffect& it = blink();
    it.m_color = color;
    it.m_seconds_left = seconds;
    it.set_period(period);
    list_for_redraw();
    if (at_once) it.step(0);
    list_for_redraw();
}

void CDisplayObject::set_blink_period(float period) {
    blink().set_period(period);
    list_for_redraw();
}

void CDisplayObject::fade_to(const Color& color) { fade().m_to = color; }

void CDisplayObject::start_fading(float seconds) {
    FadeEffect& it = fade();
    it.m_length = seconds;
    it.m_is_new = true;
    list_for_redraw();
}

bool CDisplayObject::is_fading() { return !fade().is_over(); }

void CDisplayObject::shake(const String& curve, float strength, float seconds) {
    ShakeEffect& it = effect<ShakeEffect>();
    if (it.is_over()) it.m_from = m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin);   // shaken again, it goes back to where it was
    it.m_curve = curve;
    it.m_strength = strength;
    it.m_time = 0;
    it.m_length = seconds;
    list_for_redraw();
}

}  // namespace msr::game
