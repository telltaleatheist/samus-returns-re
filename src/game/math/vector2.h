// Two floats: a place on a screen, a size.
#pragma once
namespace msr {

struct Vector2 {
    static constexpr unsigned k3dsSize = 8;
    float x;   // +0x00
    float y;   // +0x04
};

// Sine and cosine of an angle in 256ths of a turn, from a table of 256 steps with straight lines between. @ 0x00204A8C
void table_sin_cos(float steps, float& sine, float& cosine);

// Turned by an angle in radians, from the first axis to the second. @ 0x0020153C
Vector2 turned(const Vector2& v, float angle);

}  // namespace msr
