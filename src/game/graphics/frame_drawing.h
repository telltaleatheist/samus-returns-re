// What draws a frame. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/graphics/drawer.h"
#include "game/graphics/picture_effects.h"
#include "game/graphics/scene.h"

namespace msr::file {
class Registry;
}
namespace msr::resource {
class ResourceManager;
}

namespace msr::game {

struct FrameDrawing {
    ~FrameDrawing();

    void start(file::Registry& devices, resource::ResourceManager& resources);   // 0x00113A48, less the lights and what is made for effects
    void begin();                            // @ 0x0013EFC8
    void prepare(float delta);               // @ 0x0012BAB0
    void draw();                             // @ 0x0012BA84
    void present();                          // @ 0x0012BB0C, without its wait (0x00156450): docs/main-loop.md

    float m_speed = 1.0f;                    // +0x20C
    // +0x210 not kept, 4 bytes: the list of all things that go in passes; ours are found from who holds them
    Scene* m_scene = nullptr;                // +0x214
    Drawer* m_drawer = nullptr;              // +0x230
    PictureEffect m_effect = PictureEffect::kNone;   // +0x234, by choose_picture_effect
    bool m_on = false;                       // +0x23C
    bool m_paused = false;                   // +0x23D
};
extern FrameDrawing* g_frame_drawing;        // @ 0x0076F360

}  // namespace msr::game
