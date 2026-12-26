// Who is told of the blocks of a level that break. docs/tutorials.md
#pragma once
#include <cstdint>

namespace msr::game {

// vtable +0x04 of the original's is told of each change of a block, and no class's does anything there.
class BlockListener {
 public:
    static constexpr uint32_t k3dsSize = 0x4;

    virtual void block_broke() = 0;                  // vtable +0x00

 protected:
    ~BlockListener() = default;
};

}  // namespace msr::game
