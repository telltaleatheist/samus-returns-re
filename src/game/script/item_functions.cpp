// The native functions for what an entity has, and for the player's parts of the blackboard. Each ends as the original's: where there is no such
// entity, or it has no inventory, some give back 1 without a value pushed, so the script gets the last argument.
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading_steps.h"
#include "game/world/player_change.h"

namespace msr::script {

namespace {

game::CInventoryComponent* inventory_of(const char* entity) {
    const game::CEntity* const its = game::game_entities().find(StringId(entity), game::EntityLists::kAsScripts);
    return its ? dynamic_cast<game::CInventoryComponent*>(its->way(game::Way::kInventory)) : nullptr;
}

}  // namespace

int item_amount(lua_State* L) {
    const char *entity = nullptr, *item = nullptr;
    if (!read_arguments(L, "ss", &entity, &item)) return 0;
    const game::CInventoryComponent* const its = inventory_of(entity);
    if (!its) return 0;
    lua_pushnumber(L, its->amount(StringId(item)));
    return 1;
}

int set_item_amount(lua_State* L) {
    const char *entity = nullptr, *item = nullptr;
    float amount = 0;
    if (!read_arguments(L, "ssf", &entity, &item, &amount)) return 0;
    game::CInventoryComponent* const its = inventory_of(entity);
    if (!its) return 1;
    its->set(StringId(item), amount);
    return 0;
}

int has_item(lua_State* L) {
    const char *entity = nullptr, *item = nullptr;
    if (!read_arguments(L, "ss", &entity, &item)) return 0;
    if (const game::CInventoryComponent* const its = inventory_of(entity)) lua_pushboolean(L, its->has(StringId(item)));
    return 1;
}

int set_item(lua_State* L) {
    const char *entity = nullptr, *item = nullptr;
    if (!read_arguments(L, "ss", &entity, &item)) return 0;
    game::CInventoryComponent* const its = inventory_of(entity);
    if (!its) return 1;
    its->set(StringId(item), 1);
    return 0;
}

int force_convert_to_samus(lua_State*) {
    game::ask_for_samus(*game::g_game, true, true, game::StandsUp::kCrouched, StringId(), false);
    return 0;
}

int reset_player_from_blackboard(lua_State*) {
    game::reset_player();
    return 0;
}

int player_section_name(lua_State* L) {   // of the blackboard: where the player is
    lua_pushstring(L, "PLAYER");          // *0x00708AAC
    return 1;
}

}  // namespace msr::script
