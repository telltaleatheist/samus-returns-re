// What scripts know as the player's info, Game.GetPlayerInfo(): the part of the game object at +0x100. docs/lua.md.
#pragma once
#include <cstdint>

#include "game/base/handle.h"
#include "game/input/button_layout.h"
#include "game/reflection/class.h"
#include "game/reflection/declare.h"

namespace msr::game {

class CEntity;

// vtable 0x006CBEA8
class CPlayerInfo : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00798F84
    static void declare(Declare<CPlayerInfo>& d);                    // @ 0x002532A0
    const CClass* get_class() const override { return &s_class; }

    // +0x04 not kept, 28 bytes: the two button layouts: input/button_layout.h
    const ButtonLayout* m_layout = nullptr;                          // +0x20, the one in use
    // +0x24 not kept, 12 bytes: in the game object (game_object.h, from +0x124 on), and so what comes at +0x48
    Handle<CEntity> m_held_by;                                       // +0x30, a Metroid that drains her: held_player.h. There a plain pointer
    float m_free_for = 0;                                            // +0x34, seconds since none has hold of her
    bool m_panics = false;                                           // +0x38
    // +0x3C not kept, 4 bytes: a number that stays 0
    float m_drains_from = -1;                                        // +0x40, the game's time from which on she is drained, once she was taken hold of for the first time
    bool m_is_drained = false;                                       // +0x44
    // +0x48 not kept, 13 bytes: see above; the wind at its end is the game object's m_wind. At +0x54 is that she comes back on the spot after her death: its
    // constructor turns it off (0x00115BE4), nothing turns it on, and scripts have no name for it
    bool m_ice_first = false;                                        // +0x55, an enemy that is hit may freeze before its AI is asked about the hit
    int32_t m_hazards = 0;                                           // +0x58, how many places of hazard she is in, by the level's scripts
    int32_t m_heat_zones = 0;                                        // +0x5C, how many hot ones
    // +0x60 not kept, 32 bytes: the three Reserve Tanks (reserve_tanks.h), whose state is on the blackboard
    bool m_aeion_tank_is_locked = false;                             // +0x80, it doesn't help: by the scene in which she gets the Scan Pulse
    // +0x84 not kept, 16 bytes: the third of them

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
    void fill_life_tank();                                           // @ 0x00253A68, 0x00253A94
    void fill_special_energy_tank();                                 // @ 0x00253E54, 0x00253E80
    void fill_missile_tank();                                        // @ 0x00253AF0, 0x00253B1C
};
CPlayerInfo& player_info();                                          // of the game now

}  // namespace msr::game
