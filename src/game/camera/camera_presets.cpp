#include "game/camera/camera_presets.h"

#include "game/camera/camera_component.h"
#include "game/camera/camera_fx.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/script/arguments.h"

namespace msr::game {

std::vector<CCameraFX*> g_camera_presets;

// FIX (A): for a class that isn't a CCameraFX, or one nothing can be made of, the original goes on with a null object.
void add_camera_preset(const char* name, const char* class_name, const script::Properties& fields) {
    if (!name || !*name)
        return;
    const CClass* const type = class_table().find(String(class_name));
    if (!type || !type->code->create || !type->derives_from(&CCameraFX::s_class))
        return;
    auto* const preset = static_cast<CCameraFX*>(type->code->create());
    preset->id = StringId(name);
    script::set_fields(*preset, fields);
    g_camera_presets.push_back(preset);
}

namespace {
CCameraFX* preset_of(const StringId& name) {
    for (size_t i = g_camera_presets.size(); i-- > 0;)
        if (g_camera_presets[i]->id == name) return g_camera_presets[i];
    return nullptr;
}
}  // namespace

void shake_camera(const StringId& name, const Vector3& direction) {
    CCameraComponent* const camera = game_camera(game_entities());
    CCameraFX* const preset = camera ? preset_of(name) : nullptr;
    if (!preset) return;
    preset->direction = direction;
    camera->shake(*preset);
}

void stop_shaking_camera(const StringId& name) {
    CCameraComponent* const camera = game_camera(game_entities());
    if (CCameraFX* const preset = camera ? preset_of(name) : nullptr) camera->stop_shake(*preset);
}

bool camera_is_shaken(const StringId& name) {
    const CCameraComponent* const camera = game_camera(game_entities());
    CCameraFX* const preset = camera ? preset_of(name) : nullptr;
    return preset && camera->is_shaken_by(*preset);
}

void drop_camera_presets() {
    for (CCameraFX* preset : g_camera_presets)
        delete preset;
    g_camera_presets.clear();
}

}  // namespace msr::game
