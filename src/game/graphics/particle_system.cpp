#include "game/graphics/particle_system.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>

#include "crt/arm_float.h"
#include "game/graphics/particle_rules.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr uint32_t kMostParticles = 1000;   // at 0x00764854
constexpr Matrix kNoTurn{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // at 0x007C2840

// By how much one of an emitter's numbers differs this time: at most by that part of it, and one random number, or none. @ 0x001D40C4
float drawn_variance(float number, float part) {
    if (!(part > 0.0f) || std::bit_cast<int32_t>(part) > 0x3F800000) return 0.0f;
    const float most = number * part;
    return canonical(-most + random_share() * (most + most));
}

// The makers of the rules (0x0057748C, 0x00577DA0, 0x0057792C, 0x005775F4) see to it that what they work on is there for each particle.
void keep_what_it_needs(ParticleSet& set, const resource::ParticleRule& rule) {
    using resource::ParticleValue;
    const uint32_t most = set.m_most;
    switch (rule.value) {
        case ParticleValue::Life: set.m_life.keep_each(most); break;
        case ParticleValue::Place: set.m_places.keep_each(most); break;
        case ParticleValue::Axis: set.m_axis.keep_each(most); break;
        case ParticleValue::Size: set.m_size.keep_each(most); break;
        case ParticleValue::SecondSize:
            set.m_second_size.keep_each(most);
            set.m_second_sizes = rule.way == resource::RuleWay::Plus ? 2 : 1;
            break;
        case ParticleValue::Speed: set.m_speed.keep_each(most); break;
        case ParticleValue::Color: set.m_color.keep_each(most); break;
        case ParticleValue::Alpha: set.m_alpha.keep_each(most); break;
        case ParticleValue::Shift: set.m_shift.keep_each(most); break;
        case ParticleValue::Turn: set.m_turn.keep_each(most); break;
        case ParticleValue::Scale: set.m_scale.keep_each(most); break;
        case ParticleValue::Start: break;
    }
    for (const resource::ParticleRule* one = &rule; one; one = one->inner.get())
        if (one->way == resource::RuleWay::Placed) {
            set.m_axis.keep_each(most);
            set.m_speed.keep_each(most);
        }
}

// FIX (A): the original makes noise of a set's address (0x005789EC, 0x00578A68), which differs with all that was made before. Ours counts: each set has a place
// after that of the one made before it, in the memory of the original's heaps, and after the last comes the first.
uint32_t next_place() {
    constexpr uint32_t kHeaps = 0x30000000, kPlaces = 0x037C0000 / ParticleSet::k3dsSize;
    static uint32_t made = 0;
    return kHeaps + made++ % kPlaces * ParticleSet::k3dsSize;
}

}  // namespace

// One in the world has the effect's place from here on, too, but still isn't drawn there.
void ParticleSet::move(const Matrix& system) {
    m_place = system;
    if (!m_in_world) m_back = inverse(m_place);   // FIX (A): as when it is made
    m_mesh.take_joints();
    m_mesh.m_middle_in_model = {m_place.rows[0][3], m_place.rows[1][3], m_place.rows[2][3]};
    m_mesh.m_radius = 100.0f;
}

ParticleSet::ParticleSet(const resource::ParticleSet& from, const Matrix& system)
    : m_birth_rules(&from.birth), m_step_rules(&from.steps), m_kind(from.kind), m_pivot(from.pivot), m_most(std::min(from.most, kMostParticles)),
      m_stands_for(next_place()), m_order(m_most), m_place(from.in_world ? kNoTurn : system), m_system(&system), m_has_kind(from.kind != 0), m_is_kind_2(from.kind == 2), m_in_world(from.in_world) {
    m_life.m_all = from.life;
    m_places.m_all = from.place;
    m_axis.m_all = from.axis;
    m_size.m_all = from.size;
    m_second_size.m_all = from.second_size;
    m_speed.m_all = from.speed;
    m_color.m_all = from.color;
    m_alpha.m_all = from.alpha;
    m_shift.m_all = from.shift;
    m_turn.m_all = from.turn;
    m_scale.m_all = from.scale;
    m_mesh.set_joint(0, 0, m_in_world ? &kNoTurn : &system);
    if (!m_in_world) m_back = inverse(m_place);   // FIX (A): without an inverse the original keeps what lay on its stack
    m_mesh.take_joints();
    m_mesh.m_middle_in_model = {m_place.rows[0][3], m_place.rows[1][3], m_place.rows[2][3]};
    m_mesh.m_radius = 100.0f;
    std::iota(m_order.begin(), m_order.end(), 0u);
    m_emitter.keep_each(m_most);
    m_places.keep_each(m_most);
    m_moved.keep_each(m_most);
    m_birth.keep_each(m_most);
    const Vector3& speed = m_speed.m_all;
    if (0.0f < canonical(std::sqrt(speed.x * speed.x + speed.y * speed.y + speed.z * speed.z))) m_speed.keep_each(m_most);
    const auto [x, y] = m_pivot;
    const float corners[8] = {1 - x, 1 - y, -1 - x, 1 - y, 1 - x, -1 - y, -1 - x, -1 - y};
    for (int i = 0; i < 8; ++i) m_corners[i] = canonical(corners[i]);
    for (const resource::ParticleRule& rule : from.birth) keep_what_it_needs(*this, rule);
    for (const resource::ParticleRule& rule : from.steps) keep_what_it_needs(*this, rule);
}

uint32_t ParticleSet::give_birth(uint32_t count, ParticleEmitter* emitter) {
    if (m_most < count + m_alive) count = m_most - m_alive;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t particle = m_order[m_alive++];
        m_emitter.m_each[particle] = emitter;
        m_birth.m_each[particle] = m_clock;
        m_life.begin(particle);
        m_places.m_each[particle] = emitter ? emitter->birth_place() : m_places.m_all;
        m_axis.begin(particle);
        m_size.begin(particle);   // the second size isn't: it is what the last one here left
        m_speed.begin(particle);
        m_color.begin(particle);
        m_alpha.begin(particle);
        m_shift.begin(particle);
        m_turn.begin(particle);
        m_scale.begin(particle);
        m_moved.m_each[particle] = {0, 0, 0};
        for (const resource::ParticleRule& rule : *m_birth_rules) apply(rule, *this, {&particle, 1});
        if (emitter && !m_speed.m_each.empty()) m_speed.m_each[particle] = turned(emitter->m_place, m_speed.m_each[particle]);
    }
    return count;
}

void ParticleSet::grow_old(float seconds) {
    m_clock = canonical(m_clock + seconds);
    for (uint32_t left = m_alive, i = 0; left > 0; --left) {
        const uint32_t particle = m_order[i];
        if (crt::lt_or_nan(canonical(m_clock - m_birth.m_each[particle]), m_life.of(particle)))
            ++i;
        else
            std::swap(m_order[i], m_order[--m_alive]);
    }
}

void ParticleSet::step(float seconds) {
    m_stepped = true;
    grow_old(seconds);
    for (const resource::ParticleRule& rule : *m_step_rules) apply(rule, *this, {m_order.data(), m_alive});
}

void ParticleSet::step_unseen(float seconds) {
    grow_old(seconds);
    m_mesh.m_vertices = nullptr;
    m_mesh.m_parts[0].m_indices = nullptr;
}

void ParticleSet::restart() {
    m_clock = 0;
    m_alive = 0;
    m_mesh.m_vertices = nullptr;
    m_mesh.m_parts[0].m_indices = nullptr;
    m_stepped = false;
}

float ParticleSet::past_life(uint32_t particle) const { return canonical(canonical(m_clock - m_birth.m_each[particle]) / m_life.of(particle)); }

ParticleEmitter::ParticleEmitter(ParticleSet* set, const resource::ParticleEmitter& from)
    : m_set(set), m_next(from.start), m_place(place_turn_and_scale(from.place, from.angles, {1, 1, 1})), m_from(&from),
      m_goes_on(from.life < 0.0f || canonical(from.start + from.life) >= 0.0f) {}

void ParticleEmitter::restart() {
    m_clock = 0;
    m_next = m_from->start;
    m_left_over = 0;
    m_goes_on = m_from->life < 0.0f || canonical(m_from->start + m_from->life) >= 0.0f;
}

void ParticleEmitter::step(float seconds, bool seen) {
    const resource::ParticleEmitter& from = *m_from;
    m_clock = canonical(m_clock + seconds);
    m_goes_on = from.life < 0.0f || canonical(from.start + from.life) >= m_clock;
    if (!m_goes_on || !(m_clock > from.start) || !(m_clock > m_next)) return;
    m_left_over = canonical(drawn_variance(from.rate, from.rate_variance) + canonical(m_left_over + from.rate));
    if (uint32_t count = crt::to_u32(m_left_over); count != 0) {
        if (seen) count = m_set->give_birth(count, this);
        m_left_over = canonical(m_left_over - float(count));
    }
    m_next = canonical(drawn_variance(from.period, from.period_variance) + canonical(m_next + from.period));
}

Vector3 ParticleEmitter::birth_place() const {
    float x = 0, y = 0, z = 0;
    if (const uint32_t shape = m_from->shape) {
        x = random_share() * 2.0f + -1.0f;
        y = random_share() * 2.0f + -1.0f;
        z = random_share() * 2.0f + -1.0f;
        if (shape == 1) {   // round about y
            if (const float length = canonical(std::sqrt(x * x + z * z)); length != 0.0f) x /= length, z /= length;
        } else if (shape == 2) {   // a ball
            const float by = 1.0f / (std::sqrt(x * x + y * y + z * z) + std::bit_cast<float>(0x38D1B717u));
            x *= by, y *= by, z *= by;
        } else if (shape == 3) {   // a box
            const float farthest = std::max(std::max({x, y, z}), -std::min({x, y, z}));
            if (farthest <= 0.0f) {
                x = 0, y = 0, z = 1;
            } else {
                const float by = 1.0f / farthest;
                x *= by, y *= by, z *= by;
            }
        }
        const float hollow = canonical(m_from->m1C * m_from->m1C);
        const float out = canonical(std::sqrt(hollow + random_share() * (1.0f - hollow)));
        x *= out, y *= out, z *= out;
    }
    const Vector3 scale = scale_of(m_place), &size = m_from->size;
    return placed(m_place, {canonical(x * size.x * scale.x), canonical(y * size.y * scale.y), canonical(z * size.z * scale.z)});
}

void ParticleSystem::step_emitters(float seconds, bool seen) {
    for (ParticleEmitter& emitter : m_emitters) emitter.step(seconds, seen);
}

// FIX (A): a period that isn't above 0, or is too short to change the time, never ends in the original. Ours takes no whole periods then.
void ParticleSystem::step(float seconds) {
    m_left_over = canonical(m_left_over + seconds);
    if (m_seen) {
        const auto goes_down = [&](float time) { return time > m_period && canonical(time - m_period) < time; };
        if (m_emits)
            for (float time = m_left_over; goes_down(time);) {
                time -= m_period;
                step_emitters(m_period, true);
            }
        while (goes_down(m_left_over)) {
            m_left_over -= m_period;
            for (ParticleSet& set : m_sets) set.step(m_period);
        }
        if (!m_whole_periods) {
            if (m_emits) step_emitters(m_left_over, true);
            for (ParticleSet& set : m_sets) set.step(m_left_over);
            m_left_over = 0;
        }
    } else {
        if (m_emits) step_emitters(m_left_over, false);
        for (ParticleSet& set : m_sets) set.step_unseen(m_left_over);
        m_left_over = 0;
    }
    m_alive = (m_emits && std::any_of(m_emitters.begin(), m_emitters.end(), [](const ParticleEmitter& e) { return e.m_goes_on; })) ||
              std::any_of(m_sets.begin(), m_sets.end(), [](const ParticleSet& s) { return s.m_alive != 0; });
    if (m_alive) return;
    m_seen = false;
    m_left_over = 0;
}

void ParticleSystem::restart() {
    for (ParticleEmitter& emitter : m_emitters) emitter.restart();
    for (ParticleSet& set : m_sets) set.restart();
    m_left_over = 0;
    m_emits = true;
    m_alive = true;
}

void ParticleSystem::set_emits(bool on) {
    if (m_emits && !on)
        for (ParticleEmitter& emitter : m_emitters) emitter.restart();
    m_emits = on;
    if (on) m_alive = true;
}

void ParticleSystem::move(const Matrix& to) {
    m_place = to;
    for (ParticleSet& set : m_sets) set.move(m_place);
}

// One color for all materials, so each gives the next one's its own; what is drawn is each one's as it was taken. FIX (A): nothing for a fourth color.
void ParticleSystem::set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]) {
    if (material >= m_materials.size() || which >= 3) return;
    std::copy_n(color, 4, m_mix[which]);
    Material& of = m_materials[material];
    if (of.m_mix[which] != of.m_from->colors.mix[which]) return;
    of.m_mix[which] = m_mix[which];
    of.take_mix_color(which);
}

const float* ParticleSystem::find_parameter(const StringId& name) const {
    const auto found = m_parameters.find(name.hash());
    return found == m_parameters.end() ? nullptr : found->second.data();
}

// FIX (A): a resource that isn't a loaded effect gives nothing. The original reads through null.
void ParticleSystem::fill() {
    if (!m_graphics || !m_graphics->particles()) return;
    const resource::Particles& loaded = *m_graphics->particles();
    const resource::ParticleFile& file = loaded.file();
    m_period = file.period();
    m_sets.reserve(file.sets().size());
    for (const resource::ParticleSet& from : file.sets()) m_sets.emplace_back(from, m_place);
    m_materials.reserve(file.materials().size());
    for (size_t i = 0; i < file.materials().size(); ++i) m_materials.emplace_back(file.materials()[i], loaded.textures()[i].data()).take_texture_places();
    for (const resource::DrawnParticles& from : file.drawn())
        m_nodes.push_back({&m_sets[from.set].m_mesh, &m_materials[size_t(from.material - file.materials().data())], nullptr, from.m00});
    m_emitters.reserve(file.emitters().size());
    for (const resource::ParticleEmitter& from : file.emitters()) m_emitters.emplace_back(&m_sets[size_t(from.set - file.sets().data())], from);
    for (const resource::ParticleParameter& from : file.parameters()) m_parameters[name_hash(from.name)] = {from.value, from.second};   // of two of a name the last
    for (const Material& material : m_materials) m_flags |= material.m_state.flags;
    if (const float* const period = find_parameter(StringId("MinPeriod"))) m_period = *period;
    if (const float* const restricted = find_parameter(StringId("TimeStepRestricted"))) m_whole_periods = std::bit_cast<int32_t>(0.5f) < std::bit_cast<int32_t>(*restricted);
}

}  // namespace msr::game
