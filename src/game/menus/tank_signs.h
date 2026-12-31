// What the HUD shows of her Reserve Tanks, in ingame_menu_tanks.cpp. Without a menu of play these do nothing. docs/menus.md, "The Reserve Tanks"
#pragma once
#include "game/world/reserve_tanks.h"

namespace msr::game {

void read_tanks();                                        // which there are and which are full; the pictures stay. In 0x001E2FEC
void show_tank_filled(ReserveTank tank);                  // it flashes and is full. Nothing if it was. @ 0x0049C9F8, 0x0049BAF4, 0x0049D358
// It flashes and is empty, and then what it is for fills up while the game waits. @ 0x0049CE14, 0x0018C994, 0x0049D540
void show_tank_used(ReserveTank tank);
void show_missile_tank_used(bool super_missiles);         // that of missiles, by the kind it gives. 0x0049D540 with 0x0049DF94
void begin_to_fill();                                     // at once and not in the HUD's next step, as a save station lets her go. @ 0x0049ADC8

}  // namespace msr::game
