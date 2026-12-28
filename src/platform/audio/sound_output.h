// The computer's sound device, through SDL. Only the game itself opens it.
#pragma once
#include <memory>
#include <string>

#include "platform/audio/step_sound.h"

namespace msr::audio {

// The one that the system plays with; when that changes, SDL goes along. Null and why, when there is none.
std::unique_ptr<SoundDevice> open_sound_device(std::string* why);

}  // namespace msr::audio
