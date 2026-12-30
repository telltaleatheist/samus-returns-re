// The flames that burn along the whole floor while an Omega Metroid pours plasma on it: two rows of small pictures, flames and a glow over them. docs/omega.md, "The stalactites and the pool".
#pragma once
#include <array>
#include <cstdint>
#include <memory>

#include "game/graphics/billboard.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

struct HeldBillboards;

// In the original part of COmegaAIComponent.
class OmegaPoolLight {
 public:
    static constexpr uint32_t kMost = 100;

    OmegaPoolLight();                                                // in 0x00318FE8
    ~OmegaPoolLight();

    // They burn from the one place to the other, so far apart as they are wide. In 0x00317BF0
    void spread(const Vector3& from, const Vector2& to);
    // They grow while it is on, and die down after it. `ends`: it is on no more since this step, and an effect says so. @ 0x00316C98
    void step(bool on, bool ends, float speed);

    struct Place {                                                   // @ 0x00318F28
        static constexpr uint32_t k3dsSize = 0x20;
        Place();
        float m_size;                                // +0x00, by chance 0.5 to 1.5 times as high as usual
        float m_depth;                               // +0x04, by chance
        float m_grown = 0;                           // +0x08, 0 to 1
        float m_faster;                              // +0x0C, by chance, how much it grows in a step beyond the usual
        uint32_t m_steps = 0;                        // +0x10
        Vector3 m_at{0, 0, 0};                       // +0x14
    };

    std::array<Place, kMost> m_places;               // +0x277C of the AI
    uint32_t m_count = 0;                            // +0xB50, so many of them burn
    std::array<Billboard, kMost> m_flames;           // +0xB58
    std::array<Billboard, kMost> m_glows;            // +0x196C

 private:
    std::unique_ptr<HeldBillboards> m_shown_flames;  // +0xB54
    std::unique_ptr<HeldBillboards> m_shown_glows;   // +0x1968
};

}  // namespace msr::game
