#include "game/graphics/particle_system.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numeric>

#include "crt/arm_float.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr uint32_t kMostParticles = 1000;   // at 0x00764854
constexpr Matrix kNoTurn{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};   // at 0x007C2840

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

}  // namespace

ParticleSet::ParticleSet(const resource::ParticleSet& from, const Matrix& system)
    : m_birth_rules(&from.birth), m_step_rules(&from.steps), m_kind(from.kind), m_pivot(from.pivot), m_most(std::min(from.most, kMostParticles)), m_order(m_most),
      m_place(from.in_world ? kNoTurn : system), m_has_kind(from.kind != 0), m_is_kind_2(from.kind == 2), m_in_world(from.in_world) {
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

ParticleEmitter::ParticleEmitter(ParticleSet* set, const resource::ParticleEmitter& from)
    : m_set(set), m_next(from.start), m_place(place_turn_and_scale(from.place, from.angles, {1, 1, 1})), m_from(&from),
      m_goes_on(from.life < 0.0f || canonical(from.start + from.life) >= 0.0f) {}

const float* ParticleSystem::find_parameter(const StringId& name) const {
    const auto found = m_parameters.find(name.hash());
    return found == m_parameters.end() ? nullptr : &found->second;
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
    for (const resource::ParticleParameter& from : file.parameters()) m_parameters[name_hash(from.name)] = from.value;   // of two of a name the last
    for (const Material& material : m_materials) m_flags |= material.m_state.flags;
    if (const float* const period = find_parameter(StringId("MinPeriod"))) m_period = *period;
    if (const float* const restricted = find_parameter(StringId("TimeStepRestricted"))) m_whole_periods = std::bit_cast<int32_t>(0.5f) < std::bit_cast<int32_t>(*restricted);
}

}  // namespace msr::game
