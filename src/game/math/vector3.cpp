#include "game/math/vector3.h"

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

// @ 0x001B280C
Vector3 scaled(const Vector3& v, float by) { return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)}; }

}  // namespace msr
