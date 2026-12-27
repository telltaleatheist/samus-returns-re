// A Teleport Station as a thing that Samus uses: it takes her to another one. docs/smart-objects.md, "Teleport Stations"
#pragma once
#include "game/world/usable_component.h"

namespace msr::game {

// The section of the game's blackboard with the stations that she has found: each one's name, and the level that it is in. It has its own id besides, first.
StringId teleport_locations();   // @ 0x00708E68

// vtable 0x006DBCF0. Left out: its sound as it is switched on, those before it that end as she goes (0x00593378, 0x00172CA4), and what the lower screen's HUD is told (0x00480BD8, 0x00470424).
class CTeleporterUsableComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x210;
    static CClass s_class;   // @ 0x00792CC8
    static void declare(Declare<CTeleporterUsableComponent>& d);     // @ 0x003FB28C
    const CClass* get_class() const override { return &s_class; }

    CTeleporterUsableComponent() { m_was_found = false; }            // @ 0x003FAFD8
    ~CTeleporterUsableComponent() override = default;                // @ 0x003FBF20

    void begin_play() override;                                      // @ 0x003FBF00
    void renew() override;                                           // @ 0x003FB0EC
    void player_is_reset(Blackboard& kept) override;                 // which stations she knows. @ 0x003FB478
    void step(float delta) override;                                 // @ 0x003FB8F0
    bool may_be_used() const override { return m_knows_another && CUsableComponent::may_be_used(); }   // @ 0x005C36A4
    bool can_be_used() const override { return m_knows_another; }    // @ 0x005C3744
    void find() override;                                            // @ 0x003FB97C
    void ride_begins() override;                                     // the station's script takes her there. @ 0x003FB714

    // Called by name, by its script, for whoever lets the player choose.
    void accepted_station(MemoryStream& given);                      // the station's name and its level. @ 0x003FB110
    void no_station(MemoryStream&) { end_use(false); }               // @ 0x003FB270
    void switch_on_by_name(MemoryStream&) { switch_on(); }           // by a cutscene. @ 0x003FAC94

 protected:
    void go_on_using() override;                                     // @ 0x003FB6F8
    void was_turned_on() override;                                   // @ 0x003FAEF4
    void was_turned_off() override;                                  // @ 0x003FB040
    uint32_t found_section() const override { return teleport_locations().hash(); }   // @ 0x005C3730
    StringId found_name() const override { return entity->name; }    // @ 0x005C36E0
    bool use_is_over(float) override { return false; }               // @ 0x003FB3FC
    void found_begins() override;                                    // @ 0x003FACA4
    void use_begins() override;                                      // @ 0x003FAFA4
    void leave_ends() override;                                      // she has arrived, and comes back here. @ 0x003FB404

    void switch_on();                                                // @ 0x003FACBC

    bool m_knows_another = false;                    // +0x204, and it can be used
    float m_brightens_for = 0;                       // +0x208, seconds; below 0 once it is on
    float m_seconds_to_brighten = 0.5f;              // +0x20C
};

// The station that waits for the player's choice, for whoever shows the map; they set it to none. In the original's place of asking the pause menu for it (0x00499C24): docs/map-view.md.
extern EntityHandle g_station_that_asks;

// A script's Game.OnTeleportApproached: Samus finds the station of that name. @ 0x00237778
void approach_station(const char* name);

}  // namespace msr::game
