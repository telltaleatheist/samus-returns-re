// What is shown on both screens in play: the widget that the pause menu's script has everything in. It hears of what changes, and tells the menu, which has the numbers.
// Some of its own work isn't ported: scripts can call its functions, and nothing comes of them. docs/menus.md, "The HUD".
#pragma once
#include "game/engine/game_object.h"
#include "game/menus/display_container.h"
#include "game/menus/hud_number.h"
#include "game/menus/main_menu_calls.h"

namespace msr::game {

class CIngameMenu;

// vtable 0x006E5A5C
class CHUD : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x398;
    static CClass s_class;   // @ 0x0079C574
    static void declare(Declare<CHUD>&) {}
    const CClass* get_class() const override { return &s_class; }

    ~CHUD() override;                                     // @ 0x004FD694
    void on_start() override;                             // @ 0x004FB1E8
    void on_entered(const WidgetEvent& event) override;   // @ 0x004FC894
    void step(float seconds) override;                    // @ 0x004FC7AC
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x004F6EE4

    // What harms her, for a red light. docs/menus.md, "The HUD".
    enum class Harm : uint32_t { kNone, kLowEnergy, kGoesOn, kHit, kNothing };
    Harm m_harm = Harm::kNothing;                         // ours alone: for +0x1B4, one of four objects
    Harm m_next_harm = Harm::kNothing;                    // +0x1E0
    bool m_steps_harm = false;                            // +0x1E4, a change waits for the step's end
    float m_least_energy = -1;                            // +0x1EC, nothing found sets it
    bool m_energy_is_low = false;                         // +0x1F4, the same; the original doesn't begin it either
    bool m_harm_goes_on = false;                          // +0x1F5, by scripts
    float m_hit_seconds = -1;                             // +0x1F8
    float m_hit_goes_on = -1;                             // +0x1FC
    void step_harm(float seconds);                        // @ 0x006A97A4
    void step_low_energy();                               // @ 0x004F8740

    CIngameMenu* m_menu = nullptr;                        // +0x394, that it is in. Set at 0x004F6DEC

    bool m_locked = false;                                // +0x1E8, by a script
    float m_energy = -1;                                  // +0x1F0
    PartRef<CDisplayObjectContainer> m_tanks;             // +0x27C
    PartRef<CText> m_energy_counter;                      // +0x280
    void show_hit(bool without_reaction);                 // her energy turns red for a moment. @ 0x004F7808
    struct Ammo {
        PartRef<CSprite> m_icon;
        PartRef<CText> m_counter;
        PartRef<CDisplayObject> m_selection;
    };
    std::array<Ammo, kAmmo.size()> m_ammo;                // +0x314

    // The cross of her abilities: a frame with an icon each, and what closes the corners between them.
    static constexpr size_t kAbilities = 4;
    struct AbilitySign {
        PartRef<CDisplayObjectContainer> m_parts;         // +0x00
        uint32_t m_frame = 0;                             // +0x04, of what glows over it; the original has one of them for all but the Scan Pulse, at +0x134
        uint32_t m_steps = 0;                             // +0x08, that this frame has been seen; at +0x138
    };
    std::array<AbilitySign, kAbilities> m_ability_signs;  // +0x338
    // One of them does nothing: that is heard, and its icon is red for a moment. `cannot_stop`: the Scan Pulse goes on. @ 0x004F9744
    void refuse_ability(const StringId& name, bool too_little, bool cannot_stop);
    bool m_abilities_are_taken = false;                       // +0x390, by a blow, for a time: another sound. Off @ 0x004F6ED8
    void take_abilities();                                    // @ 0x004F8900
    std::array<PartRef<CSprite>, 4> m_cancel_signs;           // +0x368, the red cross between them that grows while the button is held to end them all
    LoopedMenuSound m_cancel_hum;                             // +0x388
    void step_cancel_cross();                                  // @ 0x004F7CE0
    void show_abilities();                                // of the one who plays; and the cross and the bar of Aeion only once she has one. @ 0x004F8930
    std::array<PartRef<CDisplayObject>, 4> m_corners;     // +0x378, above at the left and the right, then below

 private:
    void find_ability_signs();                            // @ 0x004FA808
    void step_ability_signs();                            // @ 0x004FA3D0
    void show_energy(bool always);                        // of the one who plays
    void show_energy(float energy, float most, bool always);   // unless it is what is shown, or `always`. @ 0x004F9994
    void choose_harm();                                   // @ 0x004FC67C
    void change_harm(Harm next);
    void change_harm();                                   // @ 0x006A96B0
    void leave_low_energy();                              // @ 0x004F8680
    bool show_aeion();                                    // of the one who plays. @ 0x004FB15C
    void show_dna();                                      // of the one who plays, by the blackboard. @ 0x004F7B4C
    void show_ammo();                                     // @ 0x004F9A64
    void show_weapons(bool at_once);                      // the menu's buttons for what she fires
    void hear_of_item(const ItemChange& change);          // @ 0x004FA29C

    Listeners<const ItemChange&>::Listener m_hears_items; // +0x13C
    Listeners<>::Listener m_hears_second_gun;             // +0x14C
    Listeners<>::Listener m_hears_gun;                    // +0x15C
    Listeners<>::Listener m_hears_burst;                  // +0x16C
    Listeners<bool>::Listener m_hears_hit;                // +0x17C
    Listeners<>::Listener m_hears_aeion;                  // +0x19C
    Listeners<>::Listener m_hears_life;                   // +0x18C
};

CHUD* hud_in_play();                                      // null: none. @ 0x001A4D30, its +0x15C

}  // namespace msr::game
