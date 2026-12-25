// What holds the menus together: the stages, the tree's root, and what is done once a step. docs/menus.md, "The manager".
#pragma once
#include <cstdint>

#include "game/base/pair_list.h"
#include "game/input/input_listener.h"
#include "game/math/vector2.h"
#include "game/menus/stage.h"

namespace msr::game {

class CDisplayObject;
class CDisplayObjectContainer;

class MenuManager {
 public:
    static constexpr uint32_t k3dsSize = 0xEE8;

    MenuManager();                                         // @ 0x00111784
    // The original leaves the widgets behind at the end of the program, and so does ours.
    ~MenuManager() = default;                              // @ 0x00111E98
    MenuManager(const MenuManager&) = delete;
    MenuManager& operator=(const MenuManager&) = delete;

    // Makes the root and the stages, listens for input, and runs the script that makes what every menu needs.
    void start();                                          // @ 0x00111428

    MenuStage& add_stage(const StringId& name, int32_t number);   // @ 0x00127068
    MenuStage* stage(const StringId& name);                // @ 0x0044C880, null when there is none
    MenuStage* stage(int32_t number);                      // @ 0x0018C730, the first with that number
    // Measures the upper screen, and has every widget drawn anew.
    void screen_changed();                                 // @ 0x00126CDC

    PairList<StringId, MenuStage> m_stages{10};            // +0x00
    CDisplayObjectContainer* m_root = nullptr;             // +0x1C
    // +0x20 not kept, 80 bytes: the widgets being drawn anew
    // +0x70 not kept, 24 bytes: the timed work
    // +0x88 not kept, 376 bytes: fonts, their names and the symbols (game/text/fonts.h)
    // +0x200 not kept, 48 bytes: the pictures by name
    // +0x230 not kept, 152 bytes: the focus, and what is under a touch
    InputListener m_input;                                 // +0x2C8
    // +0xE30 not kept, 56 bytes: the input of this step
    uint64_t m_back = kInputB;                             // +0xE68, the pad's from start() on
    uint64_t m_accept = kInputA;                           // +0xE70
    // +0xE78 not kept, 24 bytes: a list of texts
    Vector2 m_screen_scale{1, 1};                          // +0xE90, the upper screen's size by the 3DS's
    // +0xE98 not kept, 80 bytes: the widget shown to the developers, and flags
};

extern MenuManager* g_menus;   // @ 0x0076F32C

// Makes a new widget one of the menus' under that name, with its first values. The original also gives it properties.
// @ 0x0018CE4C
void begin_widget(CDisplayObject& widget, const StringId& name);

}  // namespace msr::game
