#include "game/graphics/effect_in_pass.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/graphics/drawer.h"
#include "game/graphics/particle_system.h"
#include "game/math/directions.h"
#include "game/math/unit.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/particle_file.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

using crt::canonical;

void EffectItem::stop() {
    ParticleSystem* const old = effect();
    if (!old) return;
    m_drawn = nullptr;
    resource::Resource* const from = old->m_resource;
    delete old;   // FIX (A): at once, where the original puts it on a list for the next frame (0x00194634)
    if (from) from->manager().give_back(from);
}

void EffectItem::show(resource::Resource* file) {
    if (!file) return;
    stop();   // the original loses the one it had
    file->add_use();
    auto* const made = new ParticleSystem;
    made->set_resource(file);
    if (!made->m_graphics || !made->m_graphics->particles()) {   // it isn't an effect's file. FIX (A): the original goes on with null
        delete made;
        file->manager().give_back(file);
        return;
    }
    m_drawn = made;
    if (const float* const turns = made->find_parameter(StringId("AutoOrient"))) m_turns_ahead = *turns > 0.0f;
    if (const float* const blocked = made->find_parameter(StringId("BlockRotate"))) m_can_turn = *blocked <= 0.0f;
    // As many steps as fill the first number's seconds, each of the second's. But they are 0 seconds long, so nothing comes of them but random numbers drawn.
    if (const float* const before = made->find_parameter(StringId("Preload"))) {
        constexpr uint32_t kMost = 10000;   // FIX (A): 100 in the game's files; the original doesn't end with a spoiled one
        const uint32_t steps = std::min(crt::to_u32(before[0] / before[1]), kMost);
        for (uint32_t i = 0; i < steps; ++i) made->step(0.0f);
    }
    for (const ParticleEmitter& emitter : made->m_emitters) {
        const Vector3 at{emitter.m_place.rows[0][3], emitter.m_place.rows[1][3], emitter.m_place.rows[2][3]}, &size = emitter.m_from->size;
        const float radius = canonical(std::sqrt(size.x * size.x + size.y * size.y + size.z * size.z));
        if (&emitter == made->m_emitters.data())
            m_bounds.set_center(at), m_bounds.set_radius(radius);
        else
            m_bounds.grow(at, radius);
    }
    if (const float* const radius = made->find_parameter(StringId("BSphereRadius"))) m_bounds.set_radius(*radius);
}

void EffectItem::move_to(const Vector3& place) {
    if (m_turns_ahead) {
        const Vector3 was = m_place.place(), way{canonical(place.x - was.x), canonical(place.y - was.y), canonical(place.z - was.z)};
        const Vector3 angles = angles_to(one_long(way));
        turn_to({canonical(angles.x + 1.57f), angles.y, angles.z});
    }
    m_place.m_matrix.rows[0][3] = place.x, m_place.m_matrix.rows[1][3] = place.y, m_place.m_matrix.rows[2][3] = place.z;
    m_changed = true;
}

void EffectItem::turn_to(const Vector3& angles) {
    if (!m_can_turn) return;
    m_place.take_angles(angles);
    m_changed = true;
}

void EffectItem::tell() {
    if (m_stays || !m_changed || !effect()) return;   // FIX (A): the original writes through null
    effect()->move(m_place.matrix());
    m_changed = false;
}

EffectInPass::EffectInPass() : m_item(new EffectItem) {}

bool EffectInPass::is_alive() const { return m_left > 0.0f && m_item->effect() && m_item->effect()->m_alive; }   // FIX (A): without an effect the original reads through null

void EffectInPass::step(float seconds) {
    if ((!m_first && !is_alive()) || !m_item->effect()) return;   // FIX (A): as there
    ParticleSystem& effect = *m_item->effect();
    effect.m_seen = m_seen || m_moved;
    seconds = own_time(seconds);
    if (m_moved) {
        m_item->take(m_place);
        m_item->tell();
        m_moved = false;
    }
    m_left = canonical(m_left - seconds);
    if (fade(seconds)) {   // all materials get their color back at the end only as the last one has it: they share one
        for (uint32_t i = 0; i < effect.m_materials.size(); ++i) {
            const float* const now = effect.m_materials[i].m_mix[0];
            effect.set_mix_color(i, 0, {now[0], now[1], now[2], unit(m_alpha)});
        }
    }
    effect.step(seconds);
    turn_later(seconds);
    if (m_off_at_end && !is_alive()) set_on(false);
    m_first = false;
}

float EffectObject::own_time(float seconds) const {
    const float speed = g_drawer->m_speed;
    if (!(0.0f < speed && m_with_scene && (speed - 0.01f > 1.0f || speed + 0.01f < 1.0f))) return seconds;
    const float by = m_least_speed > 0.0f ? m_least_speed <= 0.5f ? 0.5f : m_least_speed >= 1.0f ? 1.0f : m_least_speed : speed;
    return canonical(seconds * by);
}

void EffectInPass::set_mix_color(uint32_t which, const float (&color)[4]) {
    for (uint32_t i = 0; particles() && i < particles()->m_materials.size(); ++i) particles()->set_mix_color(i, which, color);   // FIX (A): the original reads through null
}

void EffectInPass::set_alpha(float alpha) {
    m_alpha = alpha;
    for (uint32_t i = 0; particles() && i < particles()->m_materials.size(); ++i) {   // FIX (A): as before
        const float* const now = particles()->m_materials[i].m_mix[0];
        particles()->set_mix_color(i, 0, {now[0], now[1], now[2], unit(alpha)});
    }
}

bool EffectObject::fade(float seconds) {
    if (!(0.0f < m_fade_left)) return false;
    m_fade_left = canonical(m_fade_left - seconds);
    if (m_fade_left <= 0.0f) {
        m_fade_left = 0.0f;
        if (m_off_after_fade) set_on(false);
    }
    const float part = canonical(m_fade_left / m_fade_seconds);
    if (std::bit_cast<int32_t>(part) >= 0x3F800000)
        m_alpha = m_fade_from;
    else
        m_alpha = part < 0.0f ? m_fade_to : canonical((1.0f - part) * m_fade_to + m_fade_from * part);
    return true;
}

void EffectObject::turn_later(float seconds) {
    if (!(0.0f < m_until_turned)) return;
    m_until_turned = canonical(m_until_turned - seconds);
    if (m_until_turned <= 0.0f) m_until_turned = 0.0f, set_on(m_turned_on);
}

void EffectObject::set_place(const Vector3& place) {
    if (!m_place.move_to(place)) return;
    m_moved = true;
    m_bounds.set_center(place);
}

void EffectInPass::set_angles(const Vector3& angles) {
    m_place.angles(), m_place.scale();   // both worked out before the matrix goes
    if (m_place.turn_to(angles)) m_moved = true;
}

void EffectInPass::set_scale(const Vector3& scale) {
    m_place.angles(), m_place.scale();
    if (m_place.scale_to(scale)) m_moved = true;
}

void EffectObject::take_place(const ObjectPlace& place) {
    if (m_place.is_like(place)) return;
    m_moved = true;
    m_place = place;
    m_bounds.set_center(m_place.place());
}

void EffectInPass::restart() {
    m_first = m_seen = true;
    if (ParticleSystem* const effect = m_item->effect()) effect->restart();   // FIX (A): as there
    m_item->m_changed = true;
}

void EffectObject::fade_to(float alpha, float seconds, float from, bool turns_on, bool then_off) {
    m_fade_to = alpha;
    m_fade_seconds = m_fade_left = seconds;
    m_fade_from = from < 0.0f ? m_alpha : from;
    m_off_after_fade = then_off;
    if (turns_on) set_on(true);
}

void EffectInPass::set_on(bool on) {
    if (!m_on && on) {
        m_first = true;
        m_item->move_to(m_place.place());
    }
    m_off_at_end = false;
    PassObject::set_on(on);
    m_until_turned = 0.0f;
}

void EffectObject::set_shown(bool shown) {
    if (m_shown == shown) return;
    m_shown = shown;
    if (m_layer) shown && m_on ? m_layer->m_objects->show(*this) : m_layer->m_objects->hide(*this);
}

void EffectInPass::make_ready(bool now) {
    const bool seen = now && is_alive(), shown = seen || !m_can_be_unseen;
    if (!m_seen && shown) {
        m_item->move_to(m_place.place());
        m_item->turn_to(m_place.angles());
        m_item->tell();
    }
    m_item->m_shown = shown;
    m_seen = seen;
}

void EffectObject::set_can_be_unseen(bool can) {
    if (m_can_be_unseen == can) return;
    m_can_be_unseen = can;
    if (!can) make_ready(true);
}

void EffectObject::set_sphere(const Bounds& given) {
    m_bounds.set_center(given.m_center);
    m_bounds.set_radius(given.m_radius);
}

void EffectInPass::show_file(resource::Resource* file) {
    m_item->show(file);
    m_bounds = m_item->m_bounds;
    const Vector3 middle = m_bounds.m_center;
    set_place(middle);
}

}  // namespace msr::game
