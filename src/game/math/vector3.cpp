#include "game/math/vector3.h"

#include <cmath>

#include "crt/arm_float.h"

namespace msr {

using crt::canonical;

// @ 0x001B280C
Vector3 scaled(const Vector3& v, float by) { return {canonical(v.x * by), canonical(v.y * by), canonical(v.z * by)}; }

Vector3 nearest_on_line(const Vector3& from, const Vector3& to, const Vector3& place) {
    const Vector3 way{canonical(from.x - to.x), canonical(from.y - to.y), canonical(from.z - to.z)};
    const float square = canonical(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)) + canonical(way.z * way.z));
    const Vector3 its = scaled(way, canonical(1.0f / canonical(std::sqrt(square) + 0.0001f)));
    const float at = canonical(-canonical(canonical(place.x * its.x) + canonical(place.y * its.y)) - canonical(place.z * its.z));
    const float past = canonical(canonical(canonical(its.y * from.y) + canonical(its.z * from.z)) + canonical(at + canonical(its.x * from.x)));
    const Vector3 back = scaled(its, -past);
    return {canonical(from.x + back.x), canonical(from.y + back.y), canonical(from.z + back.z)};
}

}  // namespace msr
