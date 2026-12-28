#pragma once
#include <cstdint>

namespace msr::sound {

// What someone keeps of an effect that they began, to change or end it. 0: none. One that is over is nobody's any more.
using SoundId = uint32_t;                       // the original keeps the handle's address beside it

}  // namespace msr::sound
