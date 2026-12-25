// Where the settings that every frame starts with go (Drawer::tell_frame). docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/drawer.h"

namespace msr::game {

struct AllLight {
    static constexpr uint32_t k3dsSize = 3;

    uint8_t m_color[3];                      // +0x00
};
extern AllLight g_all_light;                 // @ 0x0079F084, what lit materials are told
extern float g_76488C;                       // @ 0x0076488C

}  // namespace msr::game
