// Whom something that flies or bursts met already, so that it hits each once. docs/shots.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/world/entity.h"

namespace msr::game {

class Collider;

struct Met {
    static constexpr uint32_t k3dsSize = 0x10;
    EntityHandle m_whom;                             // +0x00
    int32_t m_group;                                 // +0x0C, of a swarm, each of which counts by itself; -1 for all others
};

struct AllMet {
    void add(CEntity& whom, const Collider* touched);
    bool has(const CEntity& whom, const Collider* touched) const;
    void clear() { m_all.clear(); }
    size_t size() const { return m_all.size(); }

    std::vector<Met> m_all;
};

}  // namespace msr::game
