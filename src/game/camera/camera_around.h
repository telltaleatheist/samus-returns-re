// A camera's file that the game's own code plays around somebody. docs/scene.md
#pragma once
#include "game/base/string_id.h"
#include "game/camera/camera_controller.h"

namespace msr { class NamedValues; }

namespace msr::game {

class CEntity;

struct CameraAround {
    StringId file{""};
    StringId camera{""};        // which one of the file's
    float exit_seconds = 0;     // "ExitInterpTime"
    bool other_side = false;    // "InvertSide"
    bool loops = false;
};
// Nothing without anybody. In the original a function of the seal's part, which reads nothing of it. @ 0x002FA4A0
void play_camera_around(CEntity* around, const CameraAround& what);
// The same as a frame of somebody's action asks for it, with the file and the options that a script would give. `corner`: the other file that it names,
// "AnimationPathCorner". @ 0x00358E9C, the end of 0x00358F44 and of 0x00359094
void play_camera_around(CEntity& around, NamedValues& given, bool corner = false, const CameraCalls& calls = {});

}  // namespace msr::game
