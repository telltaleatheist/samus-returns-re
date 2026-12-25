// What is seen of the shots in flight: small pictures along the shot, and a glow over them. docs/shots.md, "The picture of a shot".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/graphics/billboard.h"

namespace msr::game {

class Shot;
struct HeldBillboards;

// One of the pictures that make up a shot.
struct ShotPart {
    static constexpr uint32_t k3dsSize = 0x34;

    Vector3 m_shift;                            // +0x00, from the shot's place, for one that flies to the right
    float m_color[4];                           // +0x0C
    // +0x1C not kept, 4 bytes: nothing ported uses it
    uint32_t m_first_row;                       // +0x20, its pictures on the texture, which follow one another: along a row, then the next one
    uint32_t m_columns;                         // +0x24
    uint32_t m_rows;                            // +0x28
    uint32_t m_across;                          // +0x2C, half as wide as it is
    uint32_t m_up;                              // +0x30
};

// How the shots of a beam look.
struct ShotLook {                               // @ 0x0012BCD8
    static constexpr uint32_t k3dsSize = 0x44;

    std::vector<ShotPart> m_parts;              // +0x00
    // +0x08 not kept, 12 bytes: a shift for the glow that isn't used
    float m_glow_color[4] = {1, 1, 1, 1};       // +0x14
    // +0x24 not kept, 16 bytes: nothing ported uses it
    uint32_t m_glow_across = 0;                 // +0x34
    uint32_t m_glow_up = 0;                     // +0x38
    // +0x3C not kept, 8 bytes: how it grows, which the power beam's doesn't
};

class ShotPictures {
 public:
    static constexpr uint32_t kBeams = 5, kLooks = 3, kGroups = 3, kRoom = 125;

    ShotPictures();
    ~ShotPictures();
    ShotPictures& operator=(ShotPictures&&);
    void start();                               // @ 0x00117F34, the power beam's
    void end();                                 // ours alone: before the scene and the resources go
    void add(Shot& shot);                       // for one that flies, in 0x00273E94
    void show();                                // all that were added, and none is there for the next step. In 0x00273E94

    uint32_t m_counts[kBeams][kLooks] = {};               // +0x30
    uint32_t m_glow_counts[kBeams][kLooks] = {};          // +0x6C
    std::unique_ptr<HeldBillboards> m_shown[kBeams][kLooks];         // +0xA8, null: that beam's aren't seen
    std::unique_ptr<HeldBillboards> m_shown_glows[kBeams][kLooks];   // +0xE4
    // Those of one kind. All beams but the ice beam share the first group, and the third isn't used.
    Billboard m_lists[kGroups][kLooks][kRoom];            // +0x120
    Billboard m_glow_lists[kGroups][kLooks][kRoom];       // +0x9F54
    ShotLook m_looks[kBeams][kLooks];                     // +0x13D88

 private:
    static bool fill(const ShotLook& look, uint32_t part, Billboard& picture, Shot& shot);   // @ 0x00595DD0
    static void fill_glow(const ShotLook& look, Billboard& picture, const Shot& shot);       // @ 0x0059613C
};

}  // namespace msr::game
