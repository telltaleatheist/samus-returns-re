// Turns between two others.
#pragma once
#include "game/math/matrix.h"

namespace msr {

// The turn on the shortest way from one to the other. Share 0: `a`, 1: `b`; past these it goes on the same way. What the matrices have besides turns is lost. @ 0x0052264C
Matrix turned_between(const Matrix& a, const Matrix& b, float share);

}  // namespace msr
