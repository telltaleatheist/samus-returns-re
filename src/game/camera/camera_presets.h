// The camera's presets, which scripts make by name. docs/game-object.md, "The camera's presets".
#pragma once
#include <vector>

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
void drop_camera_presets();   // 0x0010ECB8 to 0x0010ED60, in the game object's destructor

}  // namespace msr::game
