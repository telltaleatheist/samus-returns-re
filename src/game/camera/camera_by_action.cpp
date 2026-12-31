#include <string>

#include "game/base/named_values.h"
#include "game/camera/camera_around.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"

namespace msr::game {

void play_camera_around(CEntity& around, NamedValues& given, bool corner, const CameraCalls& calls) {
    // All that the camera asks for by name. An action's file has only the names' hashes.
    static const StringId kFile("AnimationPath"), kCorner("AnimationPathCorner"), kOptions[] = {
        StringId("AnimID"), StringId("AnimPosOffsetX"), StringId("AnimPosOffsetY"), StringId("AnimPosOffsetZ"), StringId("Duration"), StringId("EndCallback"), StringId("Entity"),
        StringId("ExitInterpCurve"), StringId("ExitInterpStoringValues"), StringId("ExitInterpTime"), StringId("IniFrame"), StringId("InitInterpCurve"), StringId("InitInterpFactor"), StringId("InitInterpTime"),
        StringId("InvertAng"), StringId("InvertSide"), StringId("LoopAnim"), StringId("ManuallyControlled"), StringId("RawChange"), StringId("ReplaceCurrentCameraAnimation"), StringId("ResetInterpOnPossess"),
        StringId("StartCallback"), StringId("UpdateGoalParamsOnExitInterpolation"), StringId("UseBoundaries"), StringId("UseRelativeAnimTime")};
    CCameraComponent* const part = game_camera(game_entities());
    if (!part) return;
    script::Properties options;
    for (const StringId& name : kOptions) {
        bool is = false;
        int32_t whole = 0;
        float number = 0;
        String text;
        if (given.get(name.hash(), &is)) options.set(name, is);
        else if (given.get(name.hash(), &whole)) options.set(name, whole);
        else if (given.get(name.hash(), &number)) options.set(name, number);
        else if (given.get(name.hash(), &text)) options.set(name, std::string(text.c_str()));
    }
    String file;
    given.get(kFile.hash(), &file);
    if (corner) given.get(kCorner.hash(), &file);    // without one it stays the usual one
    part->play_file(options, StringId(file.c_str()), &around, calls);
}

}  // namespace msr::game
