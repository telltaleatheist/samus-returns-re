// Going from one value to another.
#pragma once
namespace msr {

// From a at t = 0 to b at t = 1, never past either. @ 0x00522904
float interpolate(float a, float b, float t);

}  // namespace msr
