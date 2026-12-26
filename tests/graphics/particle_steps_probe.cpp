// Our effects as they go on, for tests/graphics/particle_steps.py. Of each effect: the file's length, where the effect is, the file, where each set lies, the seed of the random numbers, how
// many things happen, and each as two words. After each it says how the effect stands.
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/file/pack_manager.h"
#include "game/graphics/particle_system.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t checksum(const void* from, size_t bytes) {
    uint32_t sum = ~0u;
    for (size_t i = 0; i < bytes; ++i) {
        sum ^= static_cast<const uint8_t*>(from)[i];
        for (int bit = 0; bit < 8; ++bit) sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320u : 0);
    }
    return ~sum;
}

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }

template <class T> void say(const std::vector<T>& each) { each.empty() ? void(std::printf(" -")) : void(std::printf(" %x", checksum(each.data(), each.size() * sizeof(T)))); }

void say(const ParticleSystem& one) {
    std::printf("effect %d %d %d %x\n", one.m_emits, one.m_alive, one.m_seen, bits(one.m_left_over));
    for (const ParticleEmitter& e : one.m_emitters) std::printf("emitter %x %x %x %d\n", bits(e.m_clock), bits(e.m_next), bits(e.m_left_over), e.m_goes_on);
    for (const ParticleSet& set : one.m_sets) {
        std::printf("set %x %u %d %x", bits(set.m_clock), set.m_alive, set.m_stepped, checksum(set.m_order.data(), set.m_order.size() * 4));
        std::vector<uint32_t> emitters;
        for (const ParticleEmitter* const e : set.m_emitter.m_each) emitters.push_back(e ? uint32_t(e - one.m_emitters.data()) + 1 : 0);
        say(emitters), say(set.m_birth.m_each), say(set.m_life.m_each), say(set.m_places.m_each), say(set.m_axis.m_each), say(set.m_size.m_each), say(set.m_second_size.m_each);
        say(set.m_speed.m_each), say(set.m_color.m_each), say(set.m_alpha.m_each), say(set.m_shift.m_each), say(set.m_turn.m_each), say(set.m_scale.m_each), say(set.m_moved.m_each);
        std::puts("");
    }
    std::printf("random %x\n", static_cast<unsigned>(crt::random()));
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

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

}  // namespace

int main() {
    crt::set_game_float_mode();
    OneFile rom, save;
    const auto files = file::start_files(&rom, &save);
    const auto resources = resource::start_resources(&files->devices);
    resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    uint32_t size;
    while (take(size)) {
        Matrix place;
        uint32_t seed, count;
        rom.data.resize(size);
        if (!take(place) || std::fread(rom.data.data(), 1, size, stdin) != size) return 1;
        auto* const one = static_cast<resource::GraphicsResource*>(resources->load(StringId("one"), resource::Group::Graphics, resource::kPlain));
        if (!one) return 2;
        {
            ParticleSystem effect;
            effect.m_place = place;
            effect.set_resource(one);
            for (ParticleSet& set : effect.m_sets)
                if (!take(set.m_stands_for)) return 1;
            if (!take(seed) || !take(count)) return 1;
            crt::seed_random(seed);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t what[2];
                if (!take(what)) return 1;
                switch (what[0]) {
                    case 0: effect.step(std::bit_cast<float>(what[1])); break;
                    case 1: effect.restart(); break;
                    case 2: effect.m_seen = what[1] != 0; break;
                    default: effect.m_emits = what[1] != 0;
                }
                say(effect);
            }
        }
        std::fflush(stdout);
        if (resources->give_back(one) != 0) return 3;
    }
    return 0;
}
