// What is seen where a shot hits: a burst of small pictures with a glow, or an effect. docs/shots.md, "Where a shot hits".
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/billboard.h"
#include "game/math/vector3.h"

namespace msr::game {

enum class Beam : uint8_t;
struct HeldBillboards;

// How the hits of a beam look: what goes through three values has the second at a share of the time of its own.
struct HitLook {                                // @ 0x0011ED78
    static constexpr uint32_t k3dsSize = 0x68;
    enum class Way : int32_t { kNone = -1, kEffect = 0, kPictures = 1 };

    Way m_way = Way::kNone;                     // +0x00
    uint32_t m_up = 0;                          // +0x04, half as high as it is, before its size counts
    uint32_t m_across = 0;                      // +0x08
    uint32_t m_columns = 0;                     // +0x0C, its pictures on the texture, which it goes through once
    uint32_t m_rows = 0;                        // +0x10
    bool m_one_row = false;                     // +0x14, only the first
    // +0x18 not kept, 4 bytes: nothing uses it
    StringId m_effect{""};                      // +0x1C
    float m_sizes[3] = {1, 1, 1};               // +0x20
    float m_sizes_middle = 0;                   // +0x2C
    float m_colors[3][4] = {{0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0, 1}};   // +0x30
    float m_colors_middle = 0;                  // +0x60
    float m_seconds = -1.0f;                    // +0x64, below 0: thirty pictures in a second

    float seconds() const;                      // @ 0x005A8624
};

struct ShotHit {                                // @ 0x001147C0
    static constexpr uint32_t k3dsSize = 0x2C;

    Vector3 m_at{0, 0, 0};                      // +0x00
    Vector3 m_angles{0, 0, 0};                  // +0x0C
    bool m_seen = false;                        // +0x18
    bool m_fired = false;                       // +0x19, its effect
    float m_chance = 0;                         // +0x1C, 0 to 1, drawn once for each of the thirty: how large it is and where
    float m_seconds = 0.15f;                    // +0x20
    float m_since = 0;                          // +0x24
    uint8_t m_beam = 0;                         // +0x28
    uint8_t m_look = 0;                         // +0x29
};

class ShotHits {
 public:
    static constexpr uint32_t kBeams = 5, kLooks = 4, kMost = 30, kRoom = 50;
    enum Look : uint8_t { kPlain, kCharged, kOneOfThree, kNoHarm };

    ShotHits();
    ~ShotHits();
    ShotHits& operator=(ShotHits&&);
    void draw_chances();                        // in 0x0010F86C, before the shots' pictures are set up
    void start();                               // @ 0x0011B3CC
    void end();                                 // ours alone: before the scene and the resources go
    // Nothing when thirty are seen already. @ 0x00274374
    void begin(Beam beam, uint8_t look, const Vector3& at, const Vector3& angles);
    void step(float delta);                     // the end of 0x00273E94

    std::vector<ShotHit> m_hits{kMost};                          // the shots' +0x18
    uint32_t m_counts[kBeams][kLooks] = {};                      // +0x14184
    uint32_t m_glow_counts[kBeams][kLooks] = {};                 // +0x141D4
    std::unique_ptr<HeldBillboards> m_shown[kBeams][kLooks];     // +0x14224, null: none is seen
    Billboard m_lists[kBeams][kLooks][kRoom];                    // +0x14274
    std::unique_ptr<HeldBillboards> m_shown_glows[kBeams][kLooks];   // +0x1CF14
    Billboard m_glow_lists[kBeams][kLooks][kRoom];               // +0x1CF64
    HitLook m_looks[kBeams][kLooks];                             // +0x25C04
    HitLook m_glow_looks[kBeams][kLooks];                        // +0x26424

 private:
    static bool show(const HitLook& look, ShotHit& hit, Billboard& picture);   // whether that is a picture now. @ 0x002A77BC
};

}  // namespace msr::game
