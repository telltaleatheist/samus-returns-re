// A stage: the menus' name for a layer of one of the two screens, which widgets are placed on. docs/menus.md, "Which screen
// a widget is on".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector2.h"

namespace msr::game {

struct CameraObject;

// The passes of the scene that stages draw in (scene.h, PassNumber).
enum StageNumber : int32_t { kStageDown = 1, kStageUp = 2, kStageLoadingUp = 3, kStageLoadingDown = 4 };

struct MenuStage {
    static constexpr uint32_t k3dsSize = 0x3C;

    MenuStage() = default;                         // @ 0x0013AC6C
    // Takes its camera and what its pass shows out of the scene. The one that a new stage is copied from does so too, with
    // number 0, which is the world's pass.
    ~MenuStage();                                  // @ 0x0013ACCC
    MenuStage(const MenuStage&) = default;
    MenuStage& operator=(const MenuStage&) = delete;

    void set_up(const StringId& name, int32_t number);   // @ 0x0013AB78
    void set_on(bool on);                          // @ 0x00127278
    void show();                                   // its camera shows its pass. @ 0x0016B5DC

    StringId m_name;                               // +0x00
    int32_t m_number = 0;                          // +0x04
    bool m_on = false;                             // +0x08
    float m0C = 1.0f;                              // +0x0C
    float m10 = -1.0f;                             // +0x10
    CameraObject* m_camera = nullptr;              // +0x14
    bool m_owns_camera = false;                    // +0x18
    // Its screen in pixels, and what follows from that.
    float m_width = 0.0f;                          // +0x1C
    float m_pixel_width = 0.0f;                    // +0x20, 1 by the width
    float m_height = 0.0f;                         // +0x24
    float m_pixel_height = 0.0f;                   // +0x28
    float m_width_by_height = 1.0f;                // +0x2C
    float m_height_by_width = 1.0f;                // +0x30
    float m_twice_height_by_width = 1.0f;          // +0x34
    float m_rest_of_height = 0.0f;                 // +0x38, half of what is left of 2
};

// A camera of the stage's own, in place of the last. Its place and what it sees aren't ported: no flat pass looks there.
void make_camera(MenuStage& stage);                                // @ 0x00150770

// Places and sizes on the stage with that number, from parts of the stage (0 to 1) and back. FIX (A): a number that no
// stage has gives a stage without a size, where the original reads through null.
Vector2 in_pixels(int32_t stage, const Vector2& parts);            // @ 0x0044B408, whole ones
Vector2 from_pixels(int32_t stage, const Vector2& pixels);         // @ 0x0044B470
Vector2 at_whole_pixels(int32_t stage, const Vector2& parts);      // @ 0x0044A3F0, 0x0044A464: the nearest
Vector2 at_half_pixels(int32_t stage, const Vector2& parts);       // @ 0x0044B4A8
Vector2 down_in_widths(int32_t stage, const Vector2& parts);       // @ 0x0044B230: down is a part of the width, too
Vector2 down_in_heights(int32_t stage, const Vector2& widths);     // @ 0x0044B260: the way back
Vector2 in_camera(int32_t stage, const Vector2& parts);            // @ 0x0044BBEC: -1 to 1 across, and down as far from the middle

}  // namespace msr::game
