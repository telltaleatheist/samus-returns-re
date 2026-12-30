// The player while a Metroid of Area 10 drains her. What is kept is CPlayerInfo's, from its +0x30 on. docs/larva.md, "It takes hold of her".
#pragma once

namespace msr::game {

class CEntity;

CEntity* holds_player();                             // the one that has hold of her, or null: the game's +0x130
void set_holder(CEntity* by);                        // null: none has. The ball gets a taller collider meanwhile, with room for the Metroid. @ 0x001437CC
bool is_player_drained();                            // +0x144, as hold_player() was told last
// Asked for in each step while she is held. The first time ever in a game she panics, if she stands, and can do nothing meanwhile. @ 0x00253C50, 0x00253B80, 0x00253EA8
void hold_player(bool held);
bool is_drain_put_off();                             // she panics, or was taken hold of just now for the first time. @ 0x0059FF8C
bool may_bomb_throw_ball();                          // nobody has hold of her, and has not for a step. In 0x005B23C0
void count_free_time(float delta);                   // since nobody has hold of her, and that the wind has blown. @ 0x00254300
float wind_blows_for();                              // seconds; below 0: it doesn't
void set_wind(bool blows);                           // the Metroid Queen roars. Its time begins when it does. Inline in 0x002F601C, 0x002F5FD8
void forget_kept_player();                           // as a level is loaded. @ 0x001438B8

}  // namespace msr::game
