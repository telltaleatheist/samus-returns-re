// The native functions for entities as objects, and for the ways to look at a level that scripts make themselves.
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::script {

int entity(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    game::CEntity* const its = game::game_entities().find(StringId(name), game::EntityLists::kAsScripts);
    if (!its) return 0;
    push_object(L, *its);
    return 1;
}

// From that share of the action's length on, 0 to 1, by the first half of its body that has it. That it has one at all: 0x0019DDF4.
int set_entity_action(lua_State* L) {
    const char *name = nullptr, *action = nullptr;
    float share = 0;
    if (!read_arguments(L, "ssf", &name, &action, &share)) return 0;
    const game::CEntity* const its = game::game_entities().find(StringId(name), game::EntityLists::kAsScripts);
    game::CAnimationComponent* const part = its ? game::animation_of(*its) : nullptr;
    if (!part || !part->m_actions) return 0;
    const game::Action* first = nullptr;
    for (const auto* half = part->m_actions->sets.first(); half && !first; half = half->next)
        if (half->value) first = half->value->find(StringId(action), 0);
    if (!first) return 0;
    part->play(StringId(action), 0, 1);
    if (share > 0) part->set_time(static_cast<float>(int32_t(first->frames)) * (share < 1.0f ? share : 1.0f) * 0x1.111112p-5f, true);   // a 30th
    return 0;
}

// The original gives back 1 for one that isn't there, without a value of its own on the stack: the script gets the name.
int disable_entity(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    game::CEntity* const its = game::game_entities().find(StringId(name), game::EntityLists::kAsScripts);
    if (!its) return 1;
    its->turn(false);
    return 0;
}

int create_logic_camera(lua_State* L) {
    static const StringId kController("Controller"), kStatic("Static"), kPosition("Position"), kDirection("Dir"), kField("FovX"), kMinDistance("MinExtraZDist"),
        kMaxDistance("MaxExtraZDist"), kInterp("DefaultInterp");
    const char* name = nullptr;
    Properties given;
    if (!read_arguments(L, "st", &name, &given)) return 0;
    game::CLogicCamera& camera = game::make_script_camera(StringId(name));   // the rest is 0x002733DC
    camera.controller = StringId(given.get(kController, std::string("METROID")).c_str());
    camera.is_static = given.get(kStatic, false);
    camera.position = given.get(kPosition, Vector3{0, 0, 0});
    camera.direction = given.get(kDirection, Vector3{0, 0, -1});
    camera.fov_x = given.get(kField, 45.0f);
    camera.min_extra_z_distance = given.get(kMinDistance, 0.0f), camera.max_extra_z_distance = given.get(kMaxDistance, 0.0f);
    camera.default_interpolation = given.get(kInterp, -1.0f);
    return 0;
}

int delete_logic_camera(lua_State* L) {
    const char* name = nullptr;
    if (read_arguments(L, "s", &name)) game::delete_script_camera(StringId(name));
    return 0;
}

int exists_logic_camera(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    lua_pushboolean(L, game::find_level_camera(game::game_entities(), StringId(name)) != nullptr);
    return 1;
}

}  // namespace msr::script
