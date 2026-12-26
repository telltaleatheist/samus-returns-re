// How an effect at play stands, said for the scripts that compare it with the original's: particle_steps.py has the other side.
#pragma once
#include <bit>
#include <cstdio>
#include <vector>

#include "crt/random.h"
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

}  // namespace
