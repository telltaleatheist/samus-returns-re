// Her three Reserve Tanks. Each fills up once what it is for as that is used up, and is empty then until she fills it again at a station or her ship. The original gives them for amiibo.
// Whether she has one and whether it is full is on the game's blackboard. docs/gift-bags.md, "The Reserve Tanks".
#pragma once
#include <cstddef>

namespace msr::game {

class CSpecialEnergyComponent;

enum class ReserveTank : size_t { kEnergy, kAeion, kMissiles };   // in the original three objects, from +0x60 on of the player's info
inline constexpr size_t kReserveTanks = 3;

bool has_tank(ReserveTank tank);                          // @ 0x005AC4D4
bool tank_is_full(ReserveTank tank);                      // @ 0x005AC3F4
// It fills her now if she needs it. That of energy doesn't in a place of hazard, nor where it is hot unless she has the Varia Suit. @ 0x005AC394, 0x005B8EA4
bool tank_helps(ReserveTank tank);
float amount_in_tank(ReserveTank tank);                   // of missiles; Super Missiles are a number of their own. @ 0x005B8F4C, 0x005B2F44, 0x005BD170
void fill_tank(ReserveTank tank);                         // nothing unless she has it. @ 0x005AC4E8
void empty_tank(ReserveTank tank);                        // @ 0x001BB840

// What is left with what is in the tank: whether an ability can go on. @ 0x005BD534
float aeion_with_tank(const CSpecialEnergyComponent& aeion);

}  // namespace msr::game
