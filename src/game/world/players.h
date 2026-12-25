// The three entities that are the player: Samus, her ball, and one from a file of its own ("samuszerolow"). How they are made, which of them plays,
// and how they go. docs/entities.md, "The players".
#pragma once
#include "game/engine/blackboard.h"
#include "game/world/entity_lists.h"

namespace msr::file {
class PackManager;
}

namespace msr::game {

class ActorClasses;
class GameObject;

// All of it: the ones before go, the packs are there while the three are made anew, and Samus plays. @ 0x00130444
void make_players(GameObject& game, EntityLists& lists, ActorClasses& classes, file::PackManager& packs);

// The packs. Samus's own two: `lasting`, there as long as the game is, and `for_making`, with her actor files, only while she is made.
void mount_player_packs(GameObject& game, file::PackManager& packs, bool lasting, bool for_making);     // @ 0x0012F7F4
void unmount_player_packs(GameObject& game, file::PackManager& packs, bool lasting, bool for_making);   // @ 0x00116200
// Four with her suits, or the four others that Fusion Mode has.
void mount_suits(file::PackManager& packs, bool fusion);             // @ 0x00143EB8
void unmount_suits(file::PackManager& packs, bool fusion);           // @ 0x00270764, and inline at 0x0010D144

// How hard the game is, by the profile, or as a script forced it. Inline at 0x00130444
void choose_difficulty(GameObject& game);

// Each is made once, and is the one that is there when there is one. The lists have them, but Samus and the ball step only while they play.
CEntity* make_samus(EntityLists& lists, ActorClasses& classes);      // @ 0x0014469C
CEntity* make_ball(EntityLists& lists, ActorClasses& classes);       // @ 0x001449EC
CEntity* make_zero(EntityLists& lists, ActorClasses& classes);       // @ 0x00144154
void drop_players(EntityLists& lists, ActorClasses& classes);        // @ 0x00130668

// That one plays from now on. It takes eleven parts over from the one before: life, abilities, input and more. @ 0x001E1470
void let_play(EntityLists& lists, CEntity* next);
// Samus's and the ball's parts are set back by what is kept of the game, and the scripts are told. @ 0x00144938
void reset_players(EntityLists& lists, Blackboard& kept);
void tell_player_of_level(EntityLists& lists);                       // @ 0x00156BB8, on the one that plays, or Samus

}  // namespace msr::game
