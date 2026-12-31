// The native functions of the scripts' blackboards. The original has each one compiled again for each of the three it
// gives to scripts; ours take the board as `Board`. docs/blackboards.md, "The scripts' functions".
#pragma once
#include "game/engine/game_object.h"
#include "game/lua/lua_api.h"

namespace msr::script {

// Their addresses are in the order Blackboard, ProfileBlackboard, VolatileBlackboard. Only the first two have `load`.
namespace blackboards {
int exists_props(lua_State* L, game::Blackboard& board);
int exists_prop(lua_State* L, game::Blackboard& board);
int get_prop(lua_State* L, game::Blackboard& board);
int set_prop(lua_State* L, game::Blackboard& board);
int load(lua_State* L, game::Blackboard& board);
int reset(lua_State* L, game::Blackboard& board);
int reset_with_exception_list(lua_State* L, game::Blackboard& board);
}  // namespace blackboards

template <int (*function)(lua_State*, game::Blackboard&), game::Blackboard game::GameObject::*Board>
int with_board(lua_State* L) { return function(L, game::g_game->*Board); }

int copy_board_to_checkpoint_and_save(lua_State* L);   // @ 0x00245840
int delete_blackboard_section(lua_State* L);           // @ 0x002351C8

}  // namespace msr::script
