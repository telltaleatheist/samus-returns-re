// How Ridley's stages end: the camera that shows the next one, and what comes after his last blow. docs/ridley.md, "The stages" and "His death".
#include <numbers>

#include "game/camera/camera_component.h"
#include "game/camera/ridley_camera.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/script/script_host.h"
#include "game/world/entity_lists.h"
#include "game/world/ridley_ai.h"
#include "game/world/scenario.h"
#include "game/world/sub_areas.h"

namespace msr::game {

void CRidleyAIComponent::show_stage() {
    static const StringId kCamera("RIDLEYPRESETCHANGE");
    CCameraComponent* const camera = game_camera(game_entities());
    if (auto* const its = camera ? dynamic_cast<CRidleyPresetChangeCameraCtrl*>(camera->controller(kCamera)) : nullptr) {
        its->watch(entity);
        camera->play(kCamera, false);
    }
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->grow_aeion(5.0f);
}

void CRidleyAIComponent::lie_dead() {
    constexpr float kSide = 1.57f;
    const bool is_left = entity->place.angles().y > 0;
    if (const LevelPoint* const there = landmark(String(is_left ? "LM_RidleyDeadLeft" : "LM_RidleyDeadRight"))) {
        entity->put_at(there->at);
        entity->face({0, is_left ? kSide : -kSide, 0});
    }
    if (CEntity* const her = game_entities().m_player.get()) her->show(false);
    if (CEntity* const baby = game_entities().find(StringId("Baby Hatchling"), EntityLists::kAsScripts)) baby->show(false);
    while (!turn_scenery_group(StringId("sg_circus"), true, nullptr)) {}
    script::call("CurrentScenario.OnRidleyDeathCamera");
}

}  // namespace msr::game
