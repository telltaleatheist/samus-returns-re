// What scripts know as the player's info, Game.GetPlayerInfo(): the part of the game object at +0x100. docs/lua.md.
#pragma once
#include <cstdint>

#include "game/input/button_layout.h"
#include "game/reflection/class.h"
#include "game/reflection/declare.h"

namespace msr::game {

// vtable 0x006CBEA8
class CPlayerInfo : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00798F84
    static void declare(Declare<CPlayerInfo>& d);                    // @ 0x002532A0
    const CClass* get_class() const override { return &s_class; }

    // +0x04 not kept, 28 bytes: the two button layouts: input/button_layout.h
    const ButtonLayout* m_layout = nullptr;                          // +0x20, the one in use
    // +0x24 not kept, 49 bytes: some of it is in the game object (game_object.h, from +0x124 on)
    bool m_ice_first = false;                                        // +0x55, an enemy that is hit may freeze before its AI is asked about the hit
    int32_t m_hazards = 0;                                           // +0x58, how many places of hazard she is in, by the level's scripts
    int32_t m_heat_zones = 0;                                        // +0x5C, how many hot ones
    // +0x60 not kept, 52 bytes: the three reserve tanks, whose state is on the blackboard

 private:
    const char* layout() const { return m_layout ? m_layout->name : ""; }   // @ 0x005E3DD0
    void use_layout(const char* name);                               // nothing for another name. @ 0x00253204
    void use_next_layout();                                          // @ 0x002539F4
    int32_t hazards() const { return m_hazards; }                    // @ 0x005E3E00
    void add_hazard() { ++m_hazards; }                               // @ 0x00253B6C
    void take_hazard() { --m_hazards; }                              // @ 0x00253B58
    void forget_hazards() { m_hazards = 0; }                         // @ 0x00253ABC
    int32_t heat_zones() const { return m_heat_zones; }              // @ 0x005E3DF8
    void add_heat_zone() { ++m_heat_zones; }                         // @ 0x00253B44
    void take_heat_zone() { --m_heat_zones; }                        // @ 0x00253ADC
    void forget_heat_zones() { m_heat_zones = 0; }                   // @ 0x00253A58
    void fill_life_tank();                                           // @ 0x00253A68
    void fill_special_energy_tank();                                 // @ 0x00253E54
    void fill_missile_tank();                                        // @ 0x00253AF0
};
CPlayerInfo& player_info();                                          // of the game now

// "LIFE", "SPECIAL_ENERGY" or "MISSILE": nothing unless the player has that one. @ 0x005AC4E8
void fill_reserve_tank(const char* tank);

}  // namespace msr::game
