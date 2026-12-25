// The main menu: the title, the files, the options and the gallery. docs/menus.md, "How the main menu is made".
#pragma once
#include "game/menus/display_container.h"

namespace msr::game {

// The widget everything else of it is in. vtable 0x006E5248. on_start (0x004B2FA0), which makes the parts, the step (0x004E3B60)
// and what answers buttons and touches aren't ported. The constructor (0x004E437C) sets the members to nothing; those that no
// ported code uses aren't here yet, nor are the three pictures it loads and the destructor lets go.
class CLowerScreenMenu : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x1314;
    static CClass s_class;   // @ 0x00795B34
    static void declare(Declare<CLowerScreenMenu>& d);
    const CClass* get_class() const override { return &s_class; }

    CLowerScreenMenu() = default;
    ~CLowerScreenMenu() override;                         // @ 0x004E49FC
    void on_entered(const WidgetEvent& event) override;   // @ 0x004E4194, switches its script's widget on
    void on_left(const WidgetEvent& event) override;      // @ 0x004A947C, and off

    static constexpr int32_t kFromAMode = -1, kFromNone = -2;
    int32_t m_came_from = 0;      // +0x134, one of the two above; not set by the constructor
    ObjectRef m_composition;      // +0x15C, the widget its script makes. Not its child: it deletes it by hand
};

// Makes the main menu under the menus' root and keeps it in `menu`, in place of the one that is there. `previous`: the mode
// the game was in, empty at the start. The name and the values are the game's own content. @ 0x002AE68C
void make_main_menu(ObjectRef& menu, const String& previous, const StringId& name, NamedValues& values);
// Deletes it and forgets its scripts. @ 0x002AEE3C
void take_away_main_menu(ObjectRef& menu);

// Not ported, in main_menu_calls.cpp: puts every member at its value for the start and goes to the first state. 0x004A92A0
void begin_main_menu(CLowerScreenMenu& menu);

}  // namespace msr::game
