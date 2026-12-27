// The sparks over ground that a creature electrifies: small pictures side by side along its path, and a glow over each. One creature at a time has them. docs/effects.md, "Electrified ground".
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/graphics/billboard.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"

namespace msr::game {

struct HeldBillboards;

// Part of what 0x001A3BEC makes.
struct ElectricGround {
    static constexpr uint32_t k3dsSize = 0x7094;
    static constexpr uint32_t kMost = 400;

    ElectricGround();
    ~ElectricGround();

    void use();                                        // one more who may electrify: with the first the pictures are made. @ 0x0024A3CC
    void drop();                                       // and one less. @ 0x0024A70C
    // At these places from now on, so large and in that color. @ 0x0024A210
    void show(float scale, const std::vector<Vector3>& places, const float (&color)[4]);
    void hide();                                       // @ 0x0024A1D0
    void step();                                       // the next picture of each. In 0x0011483C

    int32_t m_uses = 0;                                // +0x00
    bool m_taken = false;                              // +0x04, some creature is at it
    std::unique_ptr<HeldBillboards> m_shown;           // +0x08, null where nothing is drawn
    std::array<Billboard, kMost> m_sparks{};           // +0x0C
    std::unique_ptr<HeldBillboards> m_shown_glow;      // +0x384C
    std::array<Billboard, kMost> m_glows{};            // +0x3850
    uint32_t m_count = 0;                              // +0x7090
};

// Places along a line of `count` corners, each corner and every 35 times `scale` between, as many as there is room for. @ 0x0024A778
void add_places(float z, float scale, const Vector2* corners, uint32_t count, std::vector<Vector3>& to);

}  // namespace msr::game
