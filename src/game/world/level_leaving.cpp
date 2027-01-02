#include "game/world/level_leaving.h"

#include <string>

#include "game/engine/game_object.h"
#include "game/script/script_host.h"
#include "game/world/level_loading_steps.h"

namespace msr::game {

// Left out: what the cutscenes and the packs keep from one level for the next, which ours don't (0x0012F2FC, 0x0017F934, 0x00134588, 0x0013B7FC, 0x0013B938).
// The packs that only the level before had go in the loading's own steps.
void leave_scenario(GameObject& game) {
    stop_level_sounds();
    drop_camera_controls();
    delete_entities_going();
    delete_entities_waiting();
    set_input_on(false);
    forget_who_steps_in_cutscenes();
    take_level_down(game, kWithScripts | (game.m_request.m5A ? kWithVolatileBoard : 0));
    delete_entities_going();
}

void take_level_down(GameObject& game, uint32_t with) {
    let_effects_go();
    const bool is_there = level_is_there();
    const String name = name_of_level();
    if (is_there) {
        script::call((std::string(name.c_str()) + ".OnExit").c_str());
        take_players_out_of_scenario();
        stop_sounds_of_players();
        empty_scenario();
        delete_entities_going();
    }
    forget_level_of_camera();
    if (with & kWithVolatileBoard) game.m_volatile_board.clear();
    forget_flying_drops();
    if (is_there) {
        if (with & kWithScripts && !game.m_request.m59) {
            unload_level_script(String((std::string(name.c_str()) + "_auto").c_str()));
            unload_level_script(name);
        }
        drop_level();
    }
    delete_entities_going();
    if (with & kWithEntities) {
        delete_all_but_players();
        if (with & kWithPlayers) drop_all_players();
        empty_entity_store();
    }
    put_minimap_away();
}

}  // namespace msr::game
