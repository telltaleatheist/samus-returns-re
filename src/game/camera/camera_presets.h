// The camera's presets, which scripts make by name. docs/game-object.md, "The camera's presets".
#pragma once
#include <vector>

#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::script {
struct Properties;
}

namespace msr::game {

class CCameraFX;

// In the order they were added. Of two with one name the later is the one played. The original has a map of them in the game
// object, at +0x1344.
extern std::vector<CCameraFX*> g_camera_presets;

// Makes an object of a class derived from CCameraFX, with these fields. @ 0x0026E2D4
void add_camera_preset(const char* name, const char* class_name, const script::Properties& fields);

// The camera shakes by that preset, from its beginning; one that shakes it already forgets the direction. Nothing without a camera or a preset of that name. @ 0x0026EFC0
void shake_camera(const StringId& name, const Vector3& direction);
void stop_shaking_camera(const StringId& name);                      // @ 0x0026F3C8
bool camera_is_shaken(const StringId& name);                         // by that one, still. @ 0x0027085C

void drop_camera_presets();   // 0x0010ECB8 to 0x0010ED60, in the game object's destructor

}  // namespace msr::game
