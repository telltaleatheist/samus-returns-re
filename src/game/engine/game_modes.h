// The game's nine modes: each says what a step does. docs/game-object.md, "The nine modes".
// What a mode's step, enter and leave do is ported for the two menus (menu_modes.cpp); of the others only the calls that
// scripts put off are (mode_steps.cpp).
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/graphics/picture_effects.h"
#include "game/menus/file_summary.h"
#include "game/reflection/class.h"

namespace msr::game {

struct ScenarioRequest {
    static constexpr uint32_t k3dsSize = 0x74;

    bool m_asked = false;     // +0x00
    String m_level;           // +0x04
    String m_scenario;        // +0x18
    String m_start_point;     // +0x2C, where the player begins: an actor of the level's
    StringId m_player_name;   // +0x40, with one, and no player there yet, the player is made
    String m_camera{""};      // +0x44, one of the level's cameras, or, with a dot in it, a script's function
    uint8_t m_fade_in = 0;    // +0x58, 1: the screen comes back from black; 2: the picture behind the menus does
    bool m59 = false;         // +0x59, the scripts are told it is a reload
    bool m5A = false;         // +0x5A
    String m5C;               // +0x5C
    bool m70 = false;         // +0x70
    bool m71 = false;         // +0x71, the scenario menu's blackboard is set up
};

// The base's own functions, for the modes that don't have theirs. vtable 0x006CCC3C
class GameMode {
 public:
    explicit GameMode(const char* name);                // @ 0x00133A7C
    virtual ~GameMode();                                // +0x00, +0x04
    virtual void step(float delta);                     // +0x08 @ 0x002A7BF4, nothing
    virtual void enter(const String& previous);         // +0x10 @ 0x002A7BF8
    virtual void leave(const String& next);             // +0x14 @ 0x002A7C38, nothing
    virtual void set_up();                              // +0x18 @ 0x002A7BDC, nothing
    virtual bool steps_while_paused() const;            // +0x24 @ 0x002A7BEC, no
    virtual bool is_paused() const = 0;                 // +0x28
    virtual bool toggle_pause() = 0;                    // +0x2C, gives back whether it is paused now
    virtual void on_start();                            // +0x30 @ 0x002A7BE4, nothing
    virtual void on_stick(float x, float y);            // +0x38 @ 0x002A7BE0, nothing
    virtual void on_back();                             // +0x3C @ 0x002A7C3C, nothing
    virtual void v44();                                 // +0x44 @ 0x002A7BE8, nothing

    String m_name;                  // +0x04
    bool m_hears_start = true;      // +0x18
    bool m19 = true;                // +0x19
    bool m_hears_stick = false;     // +0x1A
    bool m_start_is_forbidden = false;   // +0x1B, by a script; nothing ported asks
    bool m_hears_back = false;      // +0x1C
};

// vtable 0x006CBD88
class IngameMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x70;

    IngameMode();                                       // @ 0x00115270
    void step(float delta) override;                    // @ 0x002513FC
    void enter(const String& previous) override;        // @ 0x00251748
    void leave(const String& next) override;            // @ 0x0025194C
    bool steps_while_paused() const override;           // @ 0x00250CA4
    bool is_paused() const override;                    // @ 0x00251BF0
    bool toggle_pause() override;                       // @ 0x0024F0B0

    bool m_paused = false;                              // +0x1D
    String m20{"gui/scripts/msemenu_ingame.lua"};       // +0x20
    String m34{""};                                     // +0x34
    String m48;                                         // +0x48
    uint32_t m5C = 0;                                   // +0x5C
    ObjectRef m_menu;                                   // +0x60, a CIngameMenu
    PictureEffect m_effect_before{};                    // +0x64, of her end: chosen again after it
    uint8_t m_end = 0;                                  // +0x68, how far the player's end is, 1 to 6; 0: there is none
    float m_end_seconds = 0.0f;                         // +0x6C, that are left of that

    void begin_end();                                   // the player died. In player_end.cpp, with the next three. @ 0x0024F68C
    void drop_end();                                    // @ 0x00250980
    bool can_open_menu() const;                         // whether START opens the pause menu now. In ingame_menu_pause.cpp, with the next. @ 0x0024FB80
    void open_map_menu();                               // asks for MAP_MENU, which closes the menus as it is left. @ 0x0024F168
    void go_on();                                       // after it, at the checkpoint. @ 0x0024F23C

 private:
    void step_end(float delta);                         // @ 0x0024FD90
};

// vtable 0x006CCD30
class MainMenuMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x25C;

    MainMenuMode();                                     // @ 0x0011EE84
    void step(float delta) override;                    // @ 0x002AEFBC
    void enter(const String& previous) override;        // @ 0x002AF0B4
    void leave(const String& next) override;            // @ 0x002AF43C
    void set_up() override;                             // @ 0x002ADE24
    bool is_paused() const override;                    // @ 0x002AF554, no
    bool toggle_pause() override;                       // @ 0x002ADE48, no
    void on_start() override;                           // @ 0x002ADE50
    void v44() override;                                // @ 0x002ADF00

    String m20{"gui/scripts/msemenu_start.lua"};        // +0x20
    String m34{""};                                     // +0x34
    String m48;                                         // +0x48
    ObjectRef m_menu;                                   // +0x5C, a CLowerScreenMenu
    FileSummary m_files[3];                             // +0x60
    int32_t m24C[3] = {-1, -1, -1};                     // +0x24C
    bool m_files_are_read = false;                      // +0x258
};

// vtable 0x006CE7F8
class IngameMenuMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;

    IngameMenuMode();                                   // @ 0x0011F0A4
    void step(float delta) override;                    // @ 0x002D70F4
    void enter(const String& previous) override;        // @ 0x002D7288
    void leave(const String& next) override;            // @ 0x002D7370
    bool steps_while_paused() const override;           // @ 0x002D70EC
    bool is_paused() const override;                    // @ 0x002D75FC, always
    bool toggle_pause() override;                       // @ 0x002D7064, yes
    void give_back_game();                              // @ 0x002D7070, never called there: leave has its own

    float m_blur = 0.0f;                                // +0x20, of the picture behind the menu, 0 to 1
    String m_leave_function{""};                        // +0x24, the script function to call on leaving
    bool m_closes_menus = false;                        // +0x38, on leaving, by menu_root.PopAllItems
};

// vtable 0x006CC664
class MapMenuMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;

    MapMenuMode();                                      // @ 0x00117ECC
    void step(float delta) override;                    // @ 0x00273858
    void enter(const String& previous) override;        // @ 0x0027398C
    void leave(const String& next) override;            // @ 0x00273A70
    bool steps_while_paused() const override;           // @ 0x00273850
    bool is_paused() const override;                    // @ 0x00273D38, always
    bool toggle_pause() override;                       // @ 0x00273790, yes
    void give_back_game();                              // @ 0x002737E0, never called there: leave has its own

    float m_blur = 0.0f;                                // +0x20, of the picture behind the menu, 0 to 1
    String m_leave_function{""};                        // +0x24
    bool m_closes_menus = false;                        // +0x38, on leaving, by menu_root.PopAllItems
};

// vtable 0x006CCBD8
class CutsceneMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x70;

    CutsceneMode();                                     // @ 0x0011ECB4
    void step(float delta) override;                    // @ 0x002A68DC
    void enter(const String& previous) override;        // @ 0x002A6C70
    void leave(const String& next) override;            // @ 0x002A6E18
    bool is_paused() const override;                    // @ 0x002A6F3C
    bool toggle_pause() override;                       // @ 0x002A6554
    void on_start() override;                           // @ 0x002A6570

    bool m_paused = false;                              // +0x1D
    bool m1E = false;                                   // +0x1E
    bool m1F = true;                                    // +0x1F
    bool m20 = false;                                   // +0x20
    bool m21 = false;                                   // +0x21
    String m28{""};                                     // +0x28
    bool m3C = false;                                   // +0x3C
    bool m3D = false;                                   // +0x3D
    uint8_t m3E = 2;                                    // +0x3E
    bool m40 = false;                                   // +0x40
    String m44{""};                                     // +0x44
    float m58 = 0.0f;                                   // +0x58
    float m5C = 0.0f;                                   // +0x5C
    float m60 = 0.0f;                                   // +0x60
    uint32_t m64 = 0;                                   // +0x64
    bool m68 = false;                                   // +0x68
    float m6C = -1.0f;                                  // +0x6C
};

// vtable 0x006CC374
class CreditsMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x16C;

    CreditsMode();                                      // @ 0x00115D14
    void step(float delta) override;                    // @ 0x00262E98
    void enter(const String& previous) override;        // @ 0x00263218
    void leave(const String& next) override;            // @ 0x0026392C
    void set_up() override;                             // @ 0x0025DDB8
    bool is_paused() const override;                    // @ 0x00263B1C, no
    bool toggle_pause() override;                       // @ 0x0025DDC4, no
    void on_start() override;                           // @ 0x0025E790
    void v44() override;                                // @ 0x00261AE0
    // +0x20 not kept, 189 bytes: the names that scroll by and the pictures, 0x115D14
    bool mDD = false;                                   // +0xDD, coming from the credits the main menu is only made anew if it is on
    // +0xDE not kept, 142 bytes: more of the same
};

// vtable 0x006CE8D0
class IntroLogosMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x68;

    IntroLogosMode();                                   // @ 0x0011F100
    void step(float delta) override;                    // @ 0x002DA5E0
    void enter(const String& previous) override;        // @ 0x002DA83C
    void leave(const String& next) override;            // @ 0x002DA974
    void set_up() override;                             // @ 0x002DA0AC. The start doesn't call it
    bool is_paused() const override;                    // @ 0x002DA9CC, no
    bool toggle_pause() override;                       // @ 0x002DA4D0, no
    void on_start() override;                           // @ 0x002DA4D8
    // +0x20 not kept, 72 bytes: which of its six screens, and their things, 0x11F100
};

// vtable 0x006CCEE8
class RecoveryMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x94;

    RecoveryMode();                                     // @ 0x0011EF5C
    void step(float delta) override;                    // @ 0x002B1B48
    void enter(const String& previous) override;        // @ 0x002B1EB4
    void leave(const String& next) override;            // @ 0x002B1F48, nothing
    void set_up() override;                             // @ 0x002B1B3C. The start doesn't call it
    bool is_paused() const override;                    // @ 0x002B1F4C, no
    bool toggle_pause() override;                       // @ 0x002B1B40, no

    ScenarioRequest m_request;                          // +0x20
};

// vtable 0x006CC5F8
class LoadingMode : public GameMode {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;

    LoadingMode();                                      // @ 0x00117E34
    void step(float delta) override;                    // @ 0x002729B4
    void enter(const String& previous) override;        // @ 0x00272A70
    void leave(const String& next) override;            // @ 0x00272AFC
    bool is_paused() const override;                    // @ 0x00272BD4
    bool toggle_pause() override;                       // @ 0x002726FC

    bool m_paused = false;                              // +0x1D
    String m_cutscene{""};                              // +0x20, what plays meanwhile
    bool m34 = false;                                   // +0x34
    bool m35 = false;                                   // +0x35
    uint8_t m36 = 2;                                    // +0x36
    bool m38 = false;                                   // +0x38
    String m3C{""};                                     // +0x3C
    float m50 = 0.0f;                                   // +0x50
    float m54 = 0.0f;                                   // +0x54
    float m58 = 0.0f;                                   // +0x58
};

}  // namespace msr::game
