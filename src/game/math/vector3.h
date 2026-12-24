// Three floats: a position, a direction, a scale.
#pragma once
namespace msr {

struct Vector3 {
    float x;   // +0x00
    float y;   // +0x04
    float z;   // +0x08
};

// @ 0x001B280C
Vector3 scaled(const Vector3& v, float by);

}  // namespace msr
