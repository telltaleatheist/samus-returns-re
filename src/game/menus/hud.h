// What is shown on both screens in play: the widget that the pause menu's script has everything in. It hears of what changes, and tells the menu, which has the numbers.
// Its own work for the abilities, Aeion and the rest isn't ported: scripts can call its functions, and nothing comes of them. docs/menus.md, "The HUD".
#pragma once
#include "game/engine/game_object.h"
#include "game/menus/display_container.h"
#include "game/menus/hud_number.h"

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
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x004F6EE4

    CIngameMenu* m_menu = nullptr;                        // +0x394, that it is in. Set at 0x004F6DEC

    bool m_locked = false;                                // +0x1E8, by a script
    float m_energy = -1;                                  // +0x1F0
    struct Ammo {
        PartRef<CSprite> m_icon;
        PartRef<CText> m_counter;
        PartRef<CDisplayObject> m_selection;
    };
    std::array<Ammo, kAmmo.size()> m_ammo;                // +0x314

 private:
    void show_energy(bool always);                        // of the one who plays
    void show_energy(float energy, float most, bool always);   // unless it is what is shown, or `always`. @ 0x004F9994
    void show_ammo();                                     // @ 0x004F9A64
    void hear_of_item(const ItemChange& change);          // @ 0x004FA29C

    Listeners<const ItemChange&>::Listener m_hears_items; // +0x13C
    Listeners<>::Listener m_hears_second_gun;             // +0x14C
    Listeners<>::Listener m_hears_life;                   // +0x18C
};

}  // namespace msr::game
