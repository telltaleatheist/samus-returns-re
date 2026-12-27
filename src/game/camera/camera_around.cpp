#include "game/camera/camera_around.h"

#include <string>

#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"

namespace msr::game {

void play_camera_around(CEntity* around, const CameraAround& what) {
    CCameraComponent* const part = around ? game_camera(game_entities()) : nullptr;
    if (!part) return;
    script::Properties options;
    options.set(StringId("AnimID"), std::string(what.camera.c_str()));
    options.set(StringId("Duration"), -1.0f);
    options.set(StringId("EndCallback"), std::string());
    options.set(StringId("ExitInterpStoringValues"), true);
    options.set(StringId("ExitInterpTime"), what.exit_seconds);
    options.set(StringId("ExitWantsToForceEntitiesInFOV"), false);
    options.set(StringId("HideGUI"), false);
    options.set(StringId("IniFrame"), int32_t{0});
    options.set(StringId("InitInterpFactor"), 10.0f);
    options.set(StringId("InitInterpTime"), 0.2f);
    options.set(StringId("InvertAng"), false);
    options.set(StringId("InvertSide"), what.other_side);
    options.set(StringId("LoopAnim"), what.loops);
    options.set(StringId("RawChange"), true);
    options.set(StringId("ReplaceCurrentCameraAnimation"), true);
    options.set(StringId("ResetInterpOnPossess"), false);
    options.set(StringId("StartCallback"), std::string());
    options.set(StringId("UpdateGoalParamsOnExitInterpolation"), true);
    part->play_file(options, what.file, around);
}

}  // namespace msr::game
