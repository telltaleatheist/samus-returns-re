// Our effects on what tests/graphics/particle_files.py sends: a length, where the effect is, and as many bytes. The answer is a length and a
// text that says what was made of them, or "damaged".
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "game/file/pack_manager.h"
#include "game/graphics/particle_system.h"

using namespace msr;
using namespace msr::game;

namespace {

std::string said;

void say(const char* format, ...) {
    va_list values;
    va_start(values, format);
    char line[4096];
    said.append(line, std::vsnprintf(line, sizeof line, format, values));
    va_end(values);
}

// Each word after a space.
void say_words(const void* from, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + 4 * i, 4);
        say(" %x", word);
    }
}
template <class T> void say_it(const T& one) { say_words(&one, sizeof one / 4); }

void say_clock(const resource::ParticleRule& rule) {
    say(" %u", uint32_t(rule.clock));
    if (rule.clock == resource::RuleClock::Every) say_it(rule.every), say(" %d", rule.apart);
}

void say_rule(const resource::ParticleRule& rule) {
    using resource::RuleWay;
    say(" (%u %u", uint32_t(rule.value), uint32_t(rule.way));
    if (rule.way == RuleWay::Every) {
        say_rule(*rule.inner);
        say_it(rule.numbers[0]);
    } else {
        say_words(rule.numbers.data(), rule.numbers.size());
        if (rule.inner) say_rule(*rule.inner);
    }
    if (rule.way == RuleWay::Random || rule.way == RuleWay::Outward) say(" %d", rule.flag);
    if (rule.way == RuleWay::Facing) say(" %u", rule.other);
    if (rule.way == RuleWay::Curve) {
        say_clock(rule);
        say_it(rule.length);
        for (uint32_t i = 0; i < numbers_of(rule.value); ++i) {   // the original passes over any more
            const auto& [without, keys] = rule.curves[i];
            say(" [%zu 2", keys.size());
            say_it(keys.empty() ? 0.0f : keys[0].at);
            say_it(without);
            say_words(keys.data(), 4 * keys.size());
            say("]");
        }
    }
    if (rule.way == RuleWay::Pictures) {
        say_clock(rule);
        say(" %zu %x", rule.pictures.size(), rule.columns);
        say_it(float(rule.columns - 1) * 0.5f);
        say_it(float(rule.rows - 1) * 0.5f);
        say_words(rule.pictures.data(), rule.pictures.size());
    }
    say(")");
}

template <class T> void say_numbers(const ParticleNumbers<T>& numbers, uint32_t most) {
    if constexpr (std::is_pointer_v<T>)
        say(" %d", numbers.m_all ? 1 : 0);
    else
        say_it(numbers.m_all);
    say(!most ? "." : numbers.m_each.empty() ? "-" : numbers.m_each.size() == most ? "+" : "?");
}

void say_set(const ParticleSet& set, const ParticleSystem& system) {
    const uint32_t most = set.m_most;
    say("set");
    say_numbers(set.m_emitter, most), say_numbers(set.m_birth, most), say_numbers(set.m_life, most), say_numbers(set.m_places, most), say_numbers(set.m_axis, most);
    say_numbers(set.m_size, most), say_numbers(set.m_second_size, most), say_numbers(set.m_speed, most), say_numbers(set.m_color, most), say_numbers(set.m_alpha, most);
    say_numbers(set.m_shift, most), say_numbers(set.m_turn, most), say_numbers(set.m_scale, most), say_numbers(set.m_moved, most);
    say("\nwith %d", set.m_second_sizes);
    say_it(set.m_corners), say_it(set.m_last_frame), say_it(set.m_clock), say_it(set.m270), say_it(set.m_kind), say_it(set.m_pivot), say_it(set.m_most);
    say(" %u", set.m_alive);
    say_it(set.m_place), say_it(set.m_back);
    uint64_t order = 0;
    for (uint64_t i = 0; i < set.m_order.size(); ++i) order += i * set.m_order[i];
    say(" %d %d %d %d %llu\nmesh", set.m_has_kind, set.m_is_kind_2, set.m_in_world, set.m_stepped, static_cast<unsigned long long>(order));
    const ObjectMesh& mesh = set.m_mesh;
    say(" %d %x", mesh.m_vertices ? 1 : 0, mesh.m_first_use);
    say_it(mesh.m_shift), say_it(mesh.m_shift_length), say_it(mesh.m_middle), say_it(mesh.m_size), say_it(mesh.m_middle_in_model), say_it(mesh.m_half_size), say_it(mesh.m_radius);
    say_it(mesh.m_place), say_it(mesh.m_corners);
    say(" %d %s", mesh.m_has_shift, mesh.m_parts.at(0).m_joints.at(0) == &system.m_place ? "effect" : "world");
    say_it(mesh.m_parts[0].m_rows.at(0));
    say("\nbirth");
    for (const resource::ParticleRule& rule : *set.m_birth_rules) say_rule(rule);
    say("\nstep");
    for (const resource::ParticleRule& rule : *set.m_step_rules) say_rule(rule);
    say("\n");
}

void say_effect(const ParticleSystem& one, const resource::ParticleFile& file) {
    say("effect %zu %zu %zu %zu", one.m_sets.size(), one.m_materials.size(), one.m_nodes.size(), one.m_emitters.size());
    say_it(one.m_period), say_it(one.m_left_over), say_it(one.m_place);
    say(" %x %d %d %d %d\n", one.m_flags, one.m_emits, one.m_alive, one.m_seen, one.m_whole_periods);
    for (const ParticleSet& set : one.m_sets) say_set(set, one);
    for (const Material& material : one.m_materials) say("material %s\n", material.m_from->name);
    for (const ObjectNode& node : one.m_nodes) {
        size_t set = 0;
        while (&one.m_sets.at(set).m_mesh != node.m_mesh) ++set;
        say("node %zu %td %d %x %d %d\n", set, node.m_material - one.m_materials.data(), node.m_id ? 1 : 0, node.m0C, node.m10, node.m11);
    }
    for (const ParticleEmitter& e : one.m_emitters) {
        const resource::ParticleEmitter& from = *e.m_from;
        say("emitter %td", e.m_set - one.m_sets.data());
        say_it(e.m_clock), say_it(e.m_next), say_it(e.m_left_over), say_it(e.m_place), say_it(from.place), say_it(from.size), say_it(from.life), say_it(from.start);
        say_it(from.rate), say_it(from.rate_variance), say_it(from.period), say_it(from.period_variance), say_it(from.shape), say_it(from.m1C);
        say(" %d\n", e.m_goes_on);
    }
    std::map<std::string, float> parameters;
    for (const auto& [name, value, second] : file.parameters()) parameters[name] = *one.find_parameter(StringId(name));
    for (const auto& [name, value] : parameters) say("parameter %s", name.c_str()), say_it(value), say("\n");
}

struct OneFile : file::Storage {
    std::vector<uint8_t> data;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        if (path != "one") return file::Status::NotFound;
        *out = data;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

}  // namespace

int main() {
    OneFile rom, save;
    const auto files = file::start_files(&rom, &save);
    const auto resources = resource::start_resources(&files->devices);
    resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    uint32_t size;
    while (std::fread(&size, 4, 1, stdin) == 1) {
        Matrix place;
        rom.data.resize(size);
        if (std::fread(&place, sizeof place, 1, stdin) != 1 || std::fread(rom.data.data(), 1, size, stdin) != size) return 1;
        said.clear();
        auto* const one = static_cast<resource::GraphicsResource*>(resources->load(StringId("one"), resource::Group::Graphics, resource::kPlain));
        if (!one) return 2;
        {
            ParticleSystem effect;
            effect.m_place = place;
            effect.set_resource(one);
            if (one->particles() && one->particles()->file().whole())
                say_effect(effect, one->particles()->file());
            else
                say("damaged\n");
        }
        if (resources->give_back(one) != 0 || resources->count() != 0) return 3;
        const auto length = static_cast<uint32_t>(said.size());
        std::fwrite(&length, 4, 1, stdout);
        std::fwrite(said.data(), 1, said.size(), stdout);
        std::fflush(stdout);
    }
    return 0;
}
