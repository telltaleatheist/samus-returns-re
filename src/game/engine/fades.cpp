#include "game/engine/fades.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/screen_picture.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"
#include "game/script/script_host.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kStep = 0x1.111112p-5f;          // 1/30, at 0x0014379C, 0x0015513C, 0x0057EC50
constexpr float kNearly = 0x1.0624dep-10f;       // 0.001, at 0x0012BC94, 0x00155148, 0x00594C44
constexpr float kTransitionSeconds = 0.8f;       // at 0x001205F0, 0x00335F88

int32_t bits(float x) { return std::bit_cast<int32_t>(x); }

FadeColor unit(const FadeColor& c) { return {msr::unit(c.r), msr::unit(c.g), msr::unit(c.b), msr::unit(c.a)}; }

FadeColor with_alpha(const float color[3], float alpha) { return {color[0], color[1], color[2], alpha}; }

void color_picture(ScreenPicture* picture, const FadeColor& c) {
    const float color[4] = {c.r, c.g, c.b, c.a};
    color_picture(picture, color);
}

}  // namespace

FadeRectangle::FadeRectangle() : m_shape(new FadeShape) {
    m_shape->m_picture = make_picture(fade_texture());
    place_picture(m_shape->m_picture, scale_matrix(kSize, kSize, 1.0f));
    color_picture(m_shape->m_picture, m_from);
}

FadeRectangle::~FadeRectangle() {
    free_picture(m_shape->m_picture);
    delete m_shape;
}

void FadeRectangle::start(float seconds, const FadeColor& from, const FadeColor& to) {
    m_length = canonical(seconds + kStep);
    m_time = 0.0f;
    m_from = unit(from);
    m_to = unit(to);
    m_is_fading = seconds > 0.0f;
    for (float* alpha : {&m_from.a, &m_to.a})
        if (bits(*alpha) > 0x3E7EF9DB)   // 0.249
            *alpha = 0.26f;
    const bool at_once = seconds - kNearly <= 0.0f && seconds + kNearly >= 0.0f;
    color_picture(m_shape->m_picture, at_once ? m_to : m_from);
    if (at_once)                         // else the first step does
        fill_picture(m_shape->m_picture);
}

void FadeRectangle::step(float delta) {
    if (m_shown && m_length > 0.0f) {
        if (!m_stands_still) {
            m_time = canonical(m_time + delta);
            float whole = canonical(m_length - kStep);
            if (whole < 0.0f)
                whole = 0.0f;
            const float t = whole > 0.0f ? canonical(m_time / whole) : 1.0f;
            if (m_time > m_length)
                m_length = m_time = 0.0f;
            const float at = t <= 0.0f ? 0.0f : crt::lt_or_nan(t, 1.0f) ? t : 1.0f;
            color_picture(m_shape->m_picture, unit({interpolate(m_from.r, m_to.r, at), interpolate(m_from.g, m_to.g, at),
                                                  interpolate(m_from.b, m_to.b, at), interpolate(m_from.a, m_to.a, at)}));
        }
        fill_picture(m_shape->m_picture);
    }
    m_is_fading = m_length > 0.0f;
}

ScreenFade::ScreenFade(int32_t order, bool waits_in_pause) : m_rectangle(new FadeRectangle), m_waits_in_pause(waits_in_pause) {
    m_rectangle->m_order = order;
    show_on_top_screen(*m_rectangle);
}

ScreenFade::~ScreenFade() {
    stop_showing(*m_rectangle);
    delete m_rectangle;
}

void ScreenFade::fade_out(float seconds, float alpha, const float color[3], bool holds_input) {
    if (cutscene_holds_fades())
        return;
    if (bits(seconds) >= bits(kStep))    // the rectangle adds it back
        seconds = canonical(seconds - kStep);
    m_rectangle->start(seconds, unit(with_alpha(color, 0.0f)), unit(with_alpha(color, alpha)));
    if (holds_input && seconds > 0.0f)
        hold_player_input(seconds);
    m_is_out = true;
    script::call("guicallbacks.OnFadeOutStart", {seconds});
}

void ScreenFade::fade_in(float delay, float seconds, float alpha, const float color[3]) {
    if (cutscene_holds_fades())
        return;
    if (crt::le_or_nan(delay, 0.0f)) {
        begin_fade_in(seconds, alpha, color);
        return;
    }
    m_waited = 0.0f;
    m_fade_in_waits = true;
    m_seconds = seconds;
    for (int i = 0; i < 3; ++i)
        m_color[i] = color[i];
    m_alpha = alpha;
    m_delay = delay;
}

void ScreenFade::begin_fade_in(float seconds, float alpha, const float color[3]) {
    reset_picture_colors();
    set_picture_color({1.0f, 0.0f, 0.0f, 1.0f});
    m_waited = 0.0f;
    m_rectangle->start(seconds, unit(with_alpha(color, alpha)), unit(with_alpha(color, 0.0f)));
    m_is_out = false;
}

void ScreenFade::drop_fade_in() {
    m_fade_in_waits = false;
    m_color[0] = m_color[1] = m_color[2] = m_alpha = m_seconds = m_delay = 0.0f;
}

void ScreenFade::step(float delta) {
    if (m_fade_in_waits) {
        m_waited = canonical(m_waited + delta);
        if (m_waited > m_delay) {
            begin_fade_in(m_seconds, m_alpha, m_color);
            drop_fade_in();
        }
    }
    if (m_waits_in_pause && m_rectangle->m_is_fading)
        m_rectangle->m_stands_still = g_game->is_paused();
}

void MenuFade::start(bool out, float seconds) {
    m_is_out = out;
    m_time = 0.0f;
    m_seconds = crt::le_or_nan(seconds, 0.0f) ? 0.0f : seconds;
    if (m_seconds - kNearly > 0.0f || m_seconds + kNearly < 0.0f)
        m_runs = true;
}

void MenuFade::fade_in(float seconds) { start(false, seconds); }

void MenuFade::fade_out(float seconds) {
    hold_player_input(seconds);
    start(true, seconds);
    script::call("guicallbacks.OnFadeOutStart", {seconds});
}

void MenuFade::step(float delta) {
    if (!m_runs)
        return;
    m_time = canonical(m_time + delta);
    if (m_time > m_seconds) {
        m_time = m_seconds;
        m_runs = false;
    }
    float left = 1.0f;
    if (crt::gt_or_nan(m_seconds - kNearly, 0.0f) || crt::lt_or_nan(m_seconds + kNearly, 0.0f)) {
        left = canonical(m_time / m_seconds);
        if (m_is_out)
            left = canonical(1.0f - left);
    }
    set_picture_color({1.0f, 0.0f, 0.0f, left});
}

void TransitionFade::start() {
    tell_player_of_transition(kTransitionSeconds);
    m_left = kTransitionSeconds;
}

void TransitionFade::step(float delta) {
    if (m_left >= 0.0f)
        m_left = canonical(m_left - delta);
    if (!(m_delay >= 0.0f))
        return;
    m_delay = canonical(m_delay - delta);
    if (m_delay < 0.0f && !transition_camera_is_there())
        m_left = kTransitionSeconds;
}

}  // namespace msr::game
