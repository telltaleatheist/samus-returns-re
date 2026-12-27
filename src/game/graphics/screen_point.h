// Where on the screen a place is seen.
#pragma once
#include <cstdint>

#include "game/math/matrix.h"

namespace msr::game {

struct CameraMatrices;
struct CameraView;
struct PassView;

// Counted in the pass's points. The original's picture lies on its side: x grows upward and y to the left.
struct ScreenPoint {
    int32_t x = 0, y = 0;
};
ScreenPoint on_screen(const CameraView& camera, const PassView& view, const Vector3& at);   // @ 0x001F8584
// In a pass, by its number; false when nothing is drawn or the pass has no camera.
bool find_on_screen(const Vector3& at, uint32_t pass, ScreenPoint& point);                   // @ 0x001D9BD0
bool is_on_screen(const Vector3& at);                    // of the world, on the upper screen. In 0x001BE718 and 0x00297364

// What it is made of. The first two are in camera.cpp, the last in mesh_drawing.cpp.
float field_down(float degrees, float width_by_height);   // how high a camera sees that sees so wide, in degrees. @ 0x001F814C
Matrix projection(float field, float width_by_height, float nearest, float farthest);   // @ 0x001F6B2C, its columns first
Matrix projection_of(const CameraMatrices& camera);       // as the 3DS's screen needs it, which lies on its side. @ 0x0020987C

}  // namespace msr::game
