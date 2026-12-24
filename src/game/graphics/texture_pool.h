// The textures the game has loaded: 512 records, handed out in turn. docs/resources.md, "Textures".
#pragma once
#include <array>
#include <cstdint>
#include <span>

#include "game/graphics/texture_units.h"

namespace msr::game {

class TexturePool {
 public:
    static constexpr uint32_t kMost = 512;

    TexturePool() { restart(); }
    void restart();                                              // 0x001715D8: every record free, in order

    // The first picture of a CTPK, whose texels stay where they are: the bytes must outlive the texture. Null when
    // there is none, or no record is free.
    const Texture* make(std::span<const uint8_t> pictures);      // @ 0x0054A488
    // The record is free again, and the next one to be handed out. The renderer and the texture units let go of the texels.
    void destroy(const Texture* texture);                        // @ 0x00171318

    uint32_t used() const { return used_; }                      // 0x007646E8

 private:
    std::array<Texture, kMost> records_;
    std::array<Texture*, kMost> order_;                          // 0x007AD48C, those in use first
    uint32_t used_ = 0;
};

extern TexturePool g_texture_pool;

}  // namespace msr::game
