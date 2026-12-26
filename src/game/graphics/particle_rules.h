// The rules that a set's particles are born and live by. docs/effects.md, "Rules".
#pragma once
#include <cstdint>
#include <span>

namespace msr::resource {
struct ParticleRule;
}

namespace msr::game {

struct ParticleSet;

// One of 32768 steps from 0 to 1, both of them met: the next random number's share.
float random_share();

// For each of these particles. Of all the ways these are ported: Constant, Random, Plus, Times, Straight and Move; any other does nothing.
void apply(const resource::ParticleRule& rule, ParticleSet& set, std::span<const uint32_t> particles);

}  // namespace msr::game
