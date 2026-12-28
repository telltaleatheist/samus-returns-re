#include "game/graphics/light_in_pass.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_clock.h"
#include "game/graphics/model_object.h"

namespace msr::game {

using crt::canonical;

void SceneLight::set(const float (&color)[4], float (&kept)[4], uint8_t (&bytes)[3]) {
    std::copy(color, color + 4, kept);
    for (int i = 0; i < 3; ++i) bytes[i] = uint8_t(crt::to_u32(color[i] * 255.0f));
}

DrawnLight::DrawnLight() : DrawnItem{kLightItem, 1, reinterpret_cast<ItemHolder*>(this)}, m_drawn(new SceneLight) {
    m_corner_strength_first = light()->m_corner_strength;
    m_pixel_strength_first = light()->m_pixel_strength;
}

void DrawnLight::stop() {
    delete light();
    m_drawn = nullptr;
}

void DrawnLight::settle_bounds() {
    const SceneLight& it = *light();
    const bool ends = (it.m_kind == kSpotLight || it.m_kind == kPointLight) && std::bit_cast<int32_t>(it.m_farthest) > 0x3FC00000;   // 1.5, compared as whole numbers
    m_bounds.set_center(it.m_place);
    m_bounds.set_radius(ends ? it.m_farthest : 10000000.0f);
}

void DrawnLight::move(const Vector3& to) {
    if (!light()) return;   // FIX (A): the original writes through null
    light()->m_place = to;
    settle_bounds();
}

void DrawnLight::show(SceneLight* light, bool moves) {
    stop();
    m_drawn = light;
    settle_bounds();
    if (moves) m_speed = 1.0f;
}

void SceneLight::go_to(float step) {
    m_time = step;
    if (m_length < m_time) {
        if (m_past_end == 0) m_time = m_length;
        if (m_past_end == 1 && m_length > 0)   // FIX (A): without a length the original never comes back
            while (m_length < m_time) m_time = canonical(m_time - m_length);
    }
    if (m_motion) m_motion->go_to(*this, m_time);
}

void DrawnLight::step() {
    if (!light()) return;   // FIX (A): with m_strength_too the original writes through null
    if (m_speed > 0) {
        light()->go_to(canonical(m_time + m_speed));
        m_time = light()->m_time;
        settle_bounds();
    }
    float& strength = light()->m_at_corners ? light()->m_corner_strength : light()->m_pixel_strength;
    if (m_pulse != kNoPulse && crt::gt_or_nan(m_pulse_rest_left, 0.0f)) {
        m_pulse_rest_left = canonical(m_pulse_rest_left - g_clock->m_delta);
    } else if (m_pulse == kUpAndDown) {
        const float from = m_pulse_from, to = m_pulse_to, given = m_pulse_speed;
        float next = canonical(strength + canonical(given * g_clock->m_delta));
        if (from < to) {
            if (to < next || from > next) {
                m_pulse_speed = -given;
                if (from > next) m_pulse_rest_left = m_pulse_rest;
            }
            next = next <= from ? from : crt::lt_or_nan(next, to) ? next : to;
        } else {
            if (from < next || to > next) {
                m_pulse_speed = -given;
                if (from < next) m_pulse_rest_left = m_pulse_rest;
            }
            next = crt::gt_or_nan(next, to) ? crt::lt_or_nan(next, from) ? next : from : to;
        }
        strength = next;
    } else if (m_pulse == kNothingRandom) {
        crt::random();   // what it gives isn't used
    }
    if (m_strength_of && !ModelObject::is_there(m_strength_of)) follow(nullptr, nullptr);   // FIX (A): the original goes on with the memory that a model had
    if (m_strength_too) light()->m_strength_too = *m_strength_too;
}

LightInPass::LightInPass() : m_item(new DrawnLight) { m_bounds.set_radius(0.0f); }

void LightInPass::set_shape(Shape shape) {
    m_shape = shape;
    if (shape < kPoint || shape > kDirection) return;
    const struct {
        uint16_t part;
        LightKind kind;
    } by_shape[] = {{0x200, kPointLight}, {0x100, kSpotLight}, {0x80, kDirectionLight}};
    m_item->m_part = by_shape[shape - kPoint].part;
    m_item->light()->m_kind = uint8_t(by_shape[shape - kPoint].kind);
}

void LightInPass::set_farthest(float distance) {
    m_item->light()->m_farthest = distance;
    m_item->settle_bounds();
    m_bounds = m_item->m_bounds;
    const Vector3 center = m_bounds.m_center;
    set_place(center);
}

void LightInPass::set_place(const Vector3& place) {
    if (!m_place.move_to(place)) return;
    m_moved = true;
    m_bounds.set_center(place);
    m_item->move(place);
}

void LightInPass::show(SceneLight* light, bool moves) {
    m_item->show(light, moves);
    m_bounds = m_item->m_bounds;
    const Vector3 center = m_bounds.m_center;
    set_place(center);
}

void LightInPass::set_steps(bool steps) {
    if (m_steps == steps) return;
    m_steps = steps;
    if (m_layer) steps && m_on ? m_layer->m_objects->start_steps(*this) : m_layer->m_objects->stop_steps(*this);
}

void LightInPass::step(float) {
    if (!m_on) return;
    if (m_moved) {
        m_moved = false;
        m_bounds = m_item->m_bounds;   // the original first sets the center to its place, which is then written over
    }
    m_item->step();
}

void LightInPass::set_on(bool on) {
    if (m_on == on) return;
    m_on = on;
    if (m_layer) {
        on ? m_layer->m_objects->show(*this) : m_layer->m_objects->hide(*this);   // whatever m_shown says
        on && m_steps ? m_layer->m_objects->start_steps(*this) : m_layer->m_objects->stop_steps(*this);
    }
    m_bounds = m_item->m_bounds;
    const Vector3 center = m_bounds.m_center;
    set_place(center);
}

}  // namespace msr::game
