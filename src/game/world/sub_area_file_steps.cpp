// What else happens when a sub-area's files come and go, on the game's own things. What isn't ported is named once in the log. docs/sub-areas.md, "Packs and
// actor files".
#include <string>

#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/shared_effects.h"
#include "game/sound/game_sounds.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/level_loading_steps.h"
#include "game/world/scenario_entities.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

void leave_out(const char* what) { log_once(std::string("Left out of the loading of a level, as it isn't ported: ") + what); }

CAnimatedCameraCtrl* filmed_controller(const CCameraComponent& camera) {
    static const StringId kAnimated("ANIMATED");
    return dynamic_cast<CAnimatedCameraCtrl*>(camera.controller(kAnimated));
}

}  // namespace

void stop_level_sounds() {
    if (g_sounds) g_sounds->end_all(true, false);
}
void delete_entities_going() { game_entities().delete_those_going(); }

void let_effects_go() { shared_effects().end_all(); }
// Ours reads a take as it begins, and its cast and its files go with it as it ends. docs/cutscenes.md
void drop_cutscene(const StringId&) {}
void load_cutscene(const StringId&) {}
void let_stored_entities_go(const StringId& name) { g_entity_store->delete_used(name); }
void forget_stored_entities(const StringId& name) { g_entity_store->forget(name); }
void store_entities(const List<CCharClass*>& of) { if (!g_game->m1378) g_entity_store->make_all(of); }
void let_all_stored_entities_go() { g_entity_store->forget_unused(); }

void end_filmed_camera() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (CAnimatedCameraCtrl* const its = camera ? filmed_controller(*camera) : nullptr) its->stop(), its->end();
}

void stop_filmed_camera() {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return;
    if (CAnimatedCameraCtrl* const its = filmed_controller(*camera); its && camera->first() == its) its->stop(), its->end();
    camera->drop_finished();
}

void settle_scenario() {
    if (ScenarioEntities* const scenario = game_entities().m_scenario) scenario->settle();
}

void free_put_off_drawing() {}                               // ours holds nothing back that a pack's going would leave

}  // namespace msr::game
