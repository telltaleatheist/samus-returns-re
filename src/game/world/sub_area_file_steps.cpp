// What else happens when a sub-area's files come and go, on the game's own things. What isn't ported is named once in the log. docs/sub-areas.md, "Packs and
// actor files".
#include <string>

#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/world/entity_lists.h"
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

void stop_level_sounds() { leave_out("the end of the sounds (0x001511E0)"); }
void delete_entities_going() { game_entities().delete_those_going(); }

void let_effects_go() { leave_out("the particles let go of (0x0014322C)"); }
void drop_cutscene(const StringId&) { leave_out("a sub-area's cutscenes dropped (0x00184680)"); }
void load_cutscene(const StringId&) { leave_out("a sub-area's cutscenes loaded (0x00163048)"); }
void let_stored_entities_go(const StringId&) { leave_out("the end of entities made ahead (0x00185390)"); }
void forget_stored_entities(const StringId&) { leave_out("the forgetting of entities made ahead (0x00184980)"); }
void store_entities(const List<CCharClass*>&) { leave_out("entities made ahead of a sub-area's actor files (0x00163998)"); }
void let_all_stored_entities_go() { leave_out("the end of all entities made ahead (0x00185488)"); }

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
