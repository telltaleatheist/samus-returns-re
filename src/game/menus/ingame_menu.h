// The pause menu, which is there all through play: the map, what Samus has, the options, and the question after her death.
// docs/menus.md, "The pause menu".
#pragma once
#include <array>
#include <functional>
#include <vector>

#include "game/menus/display_container.h"
#include "game/menus/hud_number.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/menu_parts.h"
#include "game/menus/message_window.h"
#include "game/menus/metroid_radar.h"
#include "game/menus/panels_lock.h"
#include "game/menus/tutorial_window.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"
#include "game/world/reserve_tanks.h"

namespace msr::game {

class CGun;
class CIngameMenu;

// The parts of the bar of Aeion. Three make a strip: its left end, its middle, which is as long as it has to be, and its right end.
struct AeionBar {
    using Strip = std::array<PartRef<CSprite>, 3>;
    Strip m_now;                       // +0x26C, +0x268, +0x270 of the menu
    Strip m_before;                    // +0x278, +0x274, +0x27C
    PartRef<CSprite> m_line;           // +0x280, as long as she can have
    Strip m_cost;                      // +0x284, +0x288, +0x28C
    PartRef<CSprite> m_frame;          // +0x290
    PartRef<CSprite> m_frame_end;      // +0x294
};

// What the HUD knows of a Reserve Tank.
struct TankSign {
    bool m_is_there = false;           // +0x00
    bool m_is_full = false;            // +0x01
    bool m_flashes = false;            // +0x02
    float m_seconds = 0;               // +0x04, that it still does
    PartRef<CSprite> m_flare;          // +0x08
};

// What is done while the menu is in a state. The original's record has eleven functions of the menu (0x58 bytes, filled by 0x0046CC14).
struct IngameMenuState {
    using Does = void (CIngameMenu::*)();
    using Steps = void (CIngameMenu::*)(float seconds);
    Does m_enter;      // +0x00
    Does m_leave;      // +0x08
    Steps m_step;      // +0x10, unless the state is about to change
    Steps m_change_a;  // +0x18, in its place while it does: m_goes_by_a and m_is_leaving say which of the two
    Steps m_change_b;  // +0x20
    Does m_back;       // +0x28
    Does m_accept;     // +0x30. The four after it are a touched large button's
};

inline constexpr size_t kLegendSigns = 31;   // of the map, that the legend can have

// vtable 0x006E4C98. Its 29 states are numbered as the original's; members that no ported code uses aren't here yet.
class CIngameMenu : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x2990;
    static CClass s_class;   // @ 0x00794714
    static void declare(Declare<CIngameMenu>&) {}
    const CClass* get_class() const override { return &s_class; }

    enum StateNumber : int32_t { kResting = 1, kPlay = 2, kOptions = 3, kControlsPage = 5, kSureToLeave = 6, kPause = 7, kAbilitiesPage = 8, kStatusPage = 9, kWorldMapPage = 10,
                                 kNewAbilityPage = 11, kNewItemPage = 12,
                                 kAmiiboPage = 16, kMarkersPage = 17, kLegendPage = 18, kRestartAtCheckpoint = 19, kRestartAtSave = 20, kEndingMessage = 22, kAfterDeath = 25, kRide = 26,
                                 kAfterEnding = 28 };
    enum PauseButton : int32_t { kPauseWorldMap, kPauseAmiibo, kPauseOptions, kPauseMarkers, kPauseLegend };   // in the order of their records

    ~CIngameMenu() override;
    void on_start() override;                             // @ 0x0045648C
    void on_entered(const WidgetEvent& event) override;   // @ 0x0049FC98, switches its script's widget on
    void on_left(const WidgetEvent& event) override;      // @ 0x0044DFE8, and off
    void on_selected(const WidgetEvent&) override {}      // @ 0x0044E028
    void on_unselected(const WidgetEvent&) override {}    // @ 0x00452440
    void step(float seconds) override;                    // @ 0x0049DFDC
    // The buttons. Each stops here, whether or not anything is done.
    void on_activated(WidgetEvent& event) override;       // @ 0x0044FD3C
    void on_cancel(WidgetEvent& event) override;          // @ 0x0049E5B0
    void on_start_button(WidgetEvent& event) override;    // @ 0x00488C30
    void on_r_button(WidgetEvent& event) override;        // @ 0x00476DD0
    void on_l_button(WidgetEvent& event) override;        // @ 0x00476C04
    void on_go_left(WidgetEvent& event) override;         // @ 0x00484FD4
    void on_go_right(WidgetEvent& event) override;        // @ 0x00488A0C
    void on_go_up(WidgetEvent& event) override;           // @ 0x004796E0
    void on_go_down(WidgetEvent& event) override;         // @ 0x00484368
    void on_left_stick_left(WidgetEvent& event) override;    // @ 0x0048CB50
    void on_left_stick_right(WidgetEvent& event) override;   // @ 0x0048F508
    void on_left_stick_up(WidgetEvent& event) override;      // @ 0x00484810
    void on_left_stick_down(WidgetEvent& event) override;    // @ 0x0048C38C

    void say_what_was_found(const StringId* area);        // null: nothing. @ 0x00485FD0
    bool open_page_of_map(StateNumber page);              // ours, for the whole map's buttons: kWorldMapPage or kStatusPage. False: no menu can open now
    bool comes_back_to_map() const { return m_state == kPlay && m_is_changing && !m_is_leaving && m_from_map; }   // ours: from such a page, and the game hasn't gone on yet
    void name_area();                                     // of the map that is shown. Of 0x0046DB44
    // Goes to a state, at once or by way of what both states do while it changes. One that isn't ported isn't gone to: the log says which.
    // @ 0x0049E630
    void go_to_state(int32_t number, bool by_a, bool at_once, bool waits_longer);

    void rest();                                          // goes to state 1, unless it is there. @ 0x00451400
    void let_play_follow(bool follows);                   // in state 1. @ 0x0049B630, 0x0049BAD8
    void tell_of_skip(bool tells) { m_tells_of_skip = tells; }   // @ 0x0049A2C8, 0x00499D34
    void play_with_hud();                                 // goes from state 1 to state 2. @ 0x00470424
    // The HUD's parts can't be used for a while: they are dimmed but for some, START opens nothing, and her guns hear nothing. docs/menus.md, "The lock of the panels"
    void lock_panels(const LitPanels& stay_lit);          // @ 0x00480BD8
    void unlock_panels(bool while_it_fills = false);      // or not while a Reserve Tank fills her up. @ 0x0047BD2C
    void unlock_for_abilities();                          // as she may use her abilities again. @ 0x0047BD24, in 0x00306410
    void set_energy(float energy, float most);            // the HUD counts to it. @ 0x0044F788, with 0x00478D54
    void set_ammo(size_t kind, float has, float most);    // the same, of kAmmo. @ 0x00478E88, 0x00479354, 0x0046FE20, with 0x00478E98
    void set_dna(float amount);                           // the same, of what she carries. @ 0x0049E3DC
    void show_seal_dna();                                 // how much the seal in use has got, of how much. @ 0x00478138, but for the map
    void show_metroids();                                 // how many are left. @ 0x00169FC0
    void set_aeion(float has, float most);                // the same, in parts of 2200. @ 0x0049E2A4
    // The scene in which she gets the Scan Pulse, by scripts: the bar shows at once what she has, and it is clear and comes back within a second.
    void show_aeion_at_once();                            // @ 0x004984B4
    void bring_aeion_back();                              // @ 0x0049883C with 0x004988DC
    void fill_aeion();                                    // @ 0x004984F8
    void grow_aeion_as_ever();                            // @ 0x00498810
    void grow_aeion(float faster);                        // so many times as fast. @ 0x0049DFA0
    // Of the Reserve Tanks, in ingame_menu_tanks.cpp; tank_signs.h says what for.
    void read_tanks();
    void show_tank_filled(ReserveTank tank);
    void show_tank_used(ReserveTank tank);
    void begin_to_fill();                                 // @ 0x0049ADC8
    void hide_rest();                                     // ours alone, with m_rests_unseen
    void hide_parts_of_hud();                             // the same, of the upper panel
    void color_top(const Color& color);                   // covers the upper screen with it. @ 0x0047A678

    BigMenuButtons big_buttons();
    BigMenuButtons pause_buttons();                       // of state 7: small, with a picture and no lines
    void go_along_pause(bool forward);                    // @ 0x00495E64, 0x00492610
    BigMenuButtons items();                               // of the page of what she has
    void turn_text_page(bool forward);                    // of the long text there. @ 0x00473EA8, 0x00479D08
    BigMenuButtons weapons();                             // for what she fires, but the fourth
    void show_weapons(bool at_once);                      // which there are, and which fires. @ 0x0048AE28
    BigMenuButtons areas();                               // of the map of the world
    void show_known_areas();                              // on it, those where she has been, and their elevators. @ 0x0014F5AC
    // The ride's: its elevator on that map, by its name there, and which way it goes. @ 0x0047621C
    void set_elevator(const char* name, bool goes_down);
    void show_ride(bool by_a);                            // goes to state 26. @ 0x0049AEBC
    void end_ride();                                      // goes from there to state 2. @ 0x0049AE90
    void say_enough_dna(const StringId& seal);            // for that one: the map goes there. She waits for its end. @ 0x0049B5D4
    void say_husk(const StringId& husk);                  // the same for one that shines, at the seal. @ 0x00499B74
    void show_new_item(bool ability);                     // goes to state 11 or 12, for what is in m_new_item. @ 0x0049AE04, 0x0047BC98

    // A button that is pressed while the new state comes is kept, and done once it is there. The numbers are the original's.
    enum KeptInput : int32_t { kKeptNone = 0, kKeptAccept = 1, kKeptBack = 2, kKeptStart = 3, kKeptL = 9, kKeptR = 10, kKeptRight = 17, kKeptLeft = 18,
                               kKeptUp = 19, kKeptDown = 20, kKeptButtonBefore = 26, kKeptNextButton = 27 };

    BigMenuButton* item_for(KeptInput way) const;         // where the stick leads from the one that is chosen on it; null: nowhere

    int32_t m_state = kResting;       // +0x134
    int32_t m_state_before = kResting;// +0x138
    int32_t m_next_state = kResting;  // +0x13C
    bool m_is_changing = false;       // +0x140, from one state to the next
    bool m_goes_by_a = false;         // +0x141, which of a state's two functions for a change is called
    bool m_is_leaving = false;        // +0x142, the old state isn't left yet
    float m_change_seconds = 0;       // +0x144
    int32_t m_change_wait = 0;        // +0x148, 2: the old state is done, 1: the next step enters the new one
    int32_t m_kept_input = kKeptNone; // +0x14C
    bool m_waits_longer = false;      // +0x150, begins that with 2
    bool m_from_map = false;          // ours alone: the page was opened from the whole map, and leads back to play
    bool m_is_in_play = true;         // +0x151, and false from when a page is asked for until play has come back
    PartRef<CDisplayObjectContainer> m_composition;       // +0x15C, the widget its script makes, with all the parts
    HudNumber m_energy;                                   // +0x164
    HudNumber m_aeion;                                    // +0x18C, no text: what the bar shows, in parts of 2200
    std::array<HudNumber, kAmmo.size()> m_ammo;           // +0x1B4, of kAmmo
    std::array<PartRef<CSprite>, 10> m_energy_tanks;      // +0x22C
    PartRef<CSprite> m_seal_icon;                         // +0x338
    HudNumber m_dna;                                      // +0x33C
    HudNumber m_seal_dna;                                 // +0x364
    HudNumber m_metroids;                                 // +0x38C, which never counts
    std::array<PartRef<CSprite>, kReserveTanks> m_hud_tanks;   // +0x254
    PartRef<CDisplayObjectContainer> m_aeion_parts;       // +0x260, all of the bar
    void show_abilities(bool on);                         // the cross and the bar. @ 0x001AF6D4
    PartRef<CDisplayObjectContainer> m_abilities;         // +0x264, the cross of her abilities
    void shake_abilities();                               // and the bar, as a wave takes them from her. @ 0x0046AA94
    AeionBar m_aeion_bar;                                 // +0x268
    MetroidRadar m_radar;                                 // +0x334, one of its widgets in the original
    Minimap m_minimap;                                    // +0x550, one of its widgets in the original
    PartRef<CDisplayObjectContainer> m_top;               // +0x568
    PartRef<CDisplayObjectContainer> m_top_info;          // +0x56C
    PartRef<CLabel> m_title;                              // +0x570
    PartRef<CDisplayObjectContainer> m_top_left;          // +0x574
    PartRef<CDisplayObjectContainer> m_top_right;         // +0x578
    PartRef<CLabel> m_title_line;                         // +0x57C
    MenuButton m_abilities_button;                        // +0x580, on as long as she has none
    MenuButton m_status_button;                           // +0x618
    MenuButton m_map_left_button;                         // +0x6B0, of L: from the status page back to the map
    MenuButton m_map_right_button;                        // +0x748, of R: from the page of abilities
    PartRef<CDisplayObject> m_ornament_right;             // +0x910
    PartRef<CDisplayObject> m_ornament_left;              // +0x914
    PartRef<CDisplayObjectContainer> m_status_data;       // +0x918, how much she has of what is counted
    std::array<PartRef<CDisplayObject>, 5> m_count_icons; // +0x91C, energy, Aeion, missiles, super missiles, power bombs
    std::array<PartRef<CLabel>, 5> m_count_texts;         // +0x930
    std::array<PartRef<CSprite>, 3> m_reserve_tanks;      // +0x944, of energy, Aeion and missiles
    PartRef<CSprite> m_samus_picture;                     // +0x950, her suit
    PartRef<CDisplayObject> m_top_ornament_left;          // +0x954
    PartRef<CDisplayObject> m_top_ornament_right;         // +0x958
    PartRef<CDisplayObjectContainer> m_bottom;            // +0x960
    MenuButton m_back;                                    // +0x964
    MenuButton m_accept;                                  // +0x9FC
    std::array<BigMenuButton, 5> m_pause_buttons;         // +0xB2C, of PauseButton, each with its picture as the mark
    PartRef<CSprite> m_button_ornament;                   // +0xD0C
    PartRef<CLabel> m_long_text;                          // +0xD10, of what is chosen on a page of what she has
    PartRef<CDisplayObject> m_more_text;                  // +0xD14, blinks: that text has another page
    PartRef<CSprite> m_bottom_ornament_left;              // +0xE50
    PartRef<CSprite> m_bottom_ornament_right;             // +0xE54
    std::array<PartRef<CDisplayObject>, 2> m_text_ornaments;   // +0xE58
    MenuButton m_text_up;                                 // +0xEB0, that text's page before
    MenuButton m_text_down;                               // +0xF48, and its next
    PartRef<CDisplayObjectContainer> m_middle;            // +0xFE0
    PartRef<CLabel> m_info;                               // +0xFE4
    std::array<BigMenuButton, 4> m_big_buttons;           // +0xFE8, each without the mark that the title's have
    PartRef<CDisplayObjectContainer> m_abilities_core;    // +0x1168
    std::array<BigMenuButton, 4> m_ability_buttons;       // +0x116C, of kAbilityItems, each with its picture as the mark
    PartRef<CDisplayObjectContainer> m_world_map;         // +0x12EC
    std::array<BigMenuButton, kWorldMapAreas.size()> m_areas;   // +0x12F0, of kWorldMapAreas, its sprites alone
    std::array<PartRef<CSprite>, kWorldMapAreas.size()> m_area_elevators;   // +0x1650
    PartRef<CSprite> m_elevator_light;                    // +0x1674
    PartRef<CSprite> m_samus_on_map;                      // +0x1678
    PartRef<CDisplayObjectContainer> m_status_core;       // +0x16DC
    std::array<BigMenuButton, 19> m_items;                // +0x16E0, of kStatusItems, each with its picture as the mark
    std::array<BigMenuButton, 4> m_weapons;               // +0x3C0, for what she fires, each with its picture as the mark
    std::array<WeaponGroup, 2> m_weapon_groups;           // ours alone: the original has their parts in three places. Those of Samus's, and the third, which is the ball's
    PartRef<CDisplayObjectContainer> m_list;              // +0x2014, the legend's
    std::array<CSprite*, kLegendSigns> m_list_rows{};     // +0x2018, each sign's strip, text and picture
    std::array<CLabel*, kLegendSigns> m_list_texts{};     // +0x2094
    std::array<CSprite*, kLegendSigns> m_list_icons{};    // +0x2110
    PartRef<CSprite> m_list_start;                        // ours alone: the line above them, which the original doesn't keep
    PartRef<CSprite> m_list_end;                          // +0x2190, the line below them
    PartRef<CSprite> m_highlight_top;                     // +0x2198
    PartRef<CSprite> m_highlight_bottom;                  // +0x219C
    PartRef<CSprite> m_circle;                            // +0x21A0
    PartRef<CSprite> m_background_logo;                   // +0x21A4
    PartRef<CSprite> m_top_fade;                          // +0x21A8, over the whole upper screen
    PartRef<CDisplayObjectContainer> m_percent;           // +0x21AC, what was found in the area
    PartRef<CText> m_percent_text;                        // +0x21B0
    PartRef<CText> m_pins_text;                           // +0x21B4, how many marks she has put on the map
    PartRef<CDisplayObjectContainer> m_pop_up;            // +0x21B8, a message in the middle of the lower screen, with a button below it
    PartRef<CLabel> m_pop_up_message;                     // +0x21BC
    MenuButton m_pop_up_accept;                           // +0x21C0
    int32_t m_ending_message = 0;                         // +0x2538, which of the messages of state 22; the original has more there, about amiibo
    PartRef<CLabel> m_skip_text;                          // +0x225C, that START skips the cutscene
    PartRef<CDisplayObjectContainer> m_windows;           // +0x2260, over the whole upper screen: the two below
    MessageWindow m_message;                              // +0x2264
    TutorialWindow m_tutorial;                            // +0x23C4
    float m_state_seconds = 0;                            // +0x23FC
    bool m_accepted = false;                              // +0x2400
    BigMenuButton* m_area = nullptr;                      // +0x2424, where she is, or the one that is chosen on the map of the world; null in one that the map doesn't have
    bool m_area_was_chosen = false;                       // +0x242C, by A there
    StringId m_her_map;                                   // +0x2430, the first level of the map that she is on, as the menu was opened
    StringId m_new_item;                                  // +0x2460, what an item last gave her
    BigMenuButton* m_chosen = nullptr;                    // +0x2488
    BigMenuButton* m_ability = nullptr;                   // +0x248C, the last that was chosen on the page of abilities
    BigMenuButton* m_item = nullptr;                      // +0x2490, the last that was chosen on the status page
    PauseButton m_chosen_in_pause = kPauseWorldMap;       // +0x2494
    float m_lines_alpha = 1;                              // +0x2498
    float m_lines_width = 1;                              // +0x249C
    float m_list_speed = 0;                               // +0x24BC, of the legend, for a step
    bool m_play_follows = false;                          // +0x24C1, state 2 comes after state 1 as soon as no cutscene plays
    bool m_amiibo_is_unlocked = false;                    // +0x2534
    bool m_is_locked = false;                             // +0x24C2
    LitPanels m_stay_lit = kAllLit;                       // +0x24C3, meanwhile
    std::array<float, 4> m_panel_light{1, 1, 1, 1};       // +0x24C8, how clear each is, of LitPanels: to 0.5
    bool m_abilities_dont_unlock = false;                  // +0x24D8, only what locked them does
    int32_t m_enough_step = 0;                            // +0x24DC, from 4 to 1; 0: nothing is said
    float m_enough_seconds = -1;                          // +0x24E0, until its end
    bool m_enough_is_husk = false;                        // +0x24E4, where the original has 1 for a seal
    int32_t m_text_page = 0;                              // +0x24E8
    int32_t m_text_pages = 1;                             // +0x24EC
    float m_text_letters = 0;                             // +0x24F0, typed so far; -1: the page is whole
    float m_more_seconds = 0;                             // +0x24F4, of how m_more_text blinks
    bool m_typing_is_heard = false;                       // +0x24F8, the original has the sound itself
    bool m_list_scrolls = false;                          // +0x2518, it is longer than the screen
    float m_on_map_seconds = 0;                           // +0x2530, of how her mark on the map glows
    LoopedMenuSound m_aeion_rises;                        // +0x2544
    LoopedMenuSound m_life_fills;                         // +0x254C, out of a Reserve Tank
    LoopedMenuSound m_ammo_fills;                         // +0x2554, the same, missiles of either kind
    float m_aeion_before = 0;                             // +0x255C, what the bar shows behind, in red: it comes after what is used up
    float m_aeion_blinks = 0;                             // +0x2560, the seconds of what an ability would take
    float m_aeion_cost_alpha = 0;                         // +0x2564, of the same
    bool m_aeion_comes_back = false;                      // +0x2572
    float m_aeion_clear = -1;                             // +0x2574, how much of the bar and the cross isn't seen meanwhile
    bool m_elevator_was_shown = false;                    // +0x2578
    bool m_elevator_goes_down = false;                    // +0x2579
    const CGun* m_shown_gun = nullptr;                    // +0x2484, the one that fired as they were last looked at; only compared
    bool m_shows_power_bombs = false;                     // +0x258C, the third weapon button does, while missiles are readied
    bool m_power_bombs_rise = true;                       // +0x258D, its light
    float m_power_bombs_light = 0;                        // +0x2590, 0 to 0.2
    PartRef<CSprite> m_elevator;                          // +0x257C
    bool m_tells_of_skip = false;                         // +0x2594
    LoopedMenuSound m_alarm;                              // +0x2598, of low energy
    LoopedMenuSound m_second_alarm;                       // +0x25A0, of very low energy
    // How one of them fills up what it is for. The numbers are the original's.
    enum FillStep : int32_t { kNothingFills = -1, kFillBegins, kEmpties, kTankFlashes, kFills, kGetsLight, kFillEnds };
    FillStep m_fill_step = kNothingFills;                 // +0x25B8
    std::array<float, 4> m_fill_to{-1, -1, -1, -1};       // +0x25BC, energy, Aeion, missiles and Super Missiles
    bool m_fills_missiles = true;                         // +0x25CC, or else Super Missiles
    std::array<TankSign, kReserveTanks> m_tank_signs;     // +0x296C
    bool m_rests_unseen = false;                          // ours alone: what isn't ported of the HUD and the map isn't seen
    bool m_reaches_all = true;                            // ours alone: the stick finds a thing on the status page where the original finds none, and the D-pad's left and right choose too
    bool m_ground_unseen = false;                         // ours alone: the pictures behind the whole of the lower screen aren't seen
    // Of what isn't ported, and only shown or hidden here. In the original each part has a member of its own.
    std::array<PartRef<CDisplayObject>, 3> m_of_play;     // +0x160, +0x298, +0x3B4: the HUD's upper, lower and side panel
    std::vector<PartRef<CDisplayObject>> m_of_map;        // +0xD18, +0x12EC
    std::vector<PartRef<CDisplayObject>> m_of_markers;    // +0xE60, the marks that are put on the map
    std::vector<PartRef<CDisplayObject>> m_of_others;     // +0x57C and on, of the other states
    std::vector<PartRef<CDisplayObject>> m_of_middle;     // +0x1168, +0x16DC, +0x2014, the same in the middle, which state 7 only hides as a whole

 private:
    static const IngameMenuState* find_state(int32_t number);   // null for one that isn't ported
    const IngameMenuState& now() const { return *find_state(m_state); }
    void enter_next_state();
    void end_change();                                    // inline in each function for a change
    void step_state(float seconds);
    void step_skip_text(float seconds);                   // @ 0x0049B470
    // In ingame_menu_input.cpp.
    bool keeps(KeptInput input);                          // whether the menu changes, and so nothing is done now
    void accept();
    void go_back();
    void go_along(bool down);
    void press_start();                                   // @ 0x00488C34
    void press_side(bool right);                          // L and R. @ 0x00476C08, 0x00476DD4
    bool is_page_of_things() const { return m_state == kAbilitiesPage || m_state == kStatusPage || m_state == kNewAbilityPage || m_state == kNewItemPage; }
    void do_kept_input();                                 // @ 0x00471904
    void answer_message(bool yes);                        // once the window that asks is there
    void accept_message() { answer_message(true); }       // @ 0x00479B70
    void decline_message() { answer_message(false); }     // @ 0x0044F824
    // The parts of on_start, in ingame_menu_parts.cpp.
    void make_screen();
    void make_windows();
    void find_top();
    void find_bottom();
    void find_middle();
    void find_background();
    void find_hud();
    void find_others();
    void find_pop_up();
    void find_world_map();
    void find_list();
    void set_title(const char* text);                     // and makes room for it
    // State 2 and the energy, in ingame_menu_play.cpp.
    void go_on_to_play();                                 // the end of 0x0044F90C
    void enter_hud();                                     // @ 0x0049E70C
    void leave_hud();                                     // @ 0x0049E3F4
    void step_message(float seconds);                     // @ 0x0048A604
    void step_hud(float seconds);                         // @ 0x0044CC48
    void step_enough_dna(float seconds);                  // @ 0x00480128
    void change_hud(float seconds);                       // @ 0x00472264
    void change_hud_and_pause(float seconds);             // @ 0x0046FEAC, to and from state 7
    void move_panels(float shown);
    void settle_lock();                                   // in 0x0049E70C
    void step_lock(float seconds);                        // @ 0x0049BB2C
    void show_hud_again();                                // in 0x0049E70C, after state 7
    void step_energy(float seconds);                      // @ 0x0047F864
    void write_energy(float energy, bool without_alarm);  // @ 0x0049CE54
    void choose_alarm(int32_t energy);                    // @ 0x0016A0A8
    void stop_alarm();
    // In ingame_menu_tanks.cpp.
    void find_tanks(const CDisplayObjectContainer* status);   // in the menu's start
    void show_tanks(const std::array<PartRef<CSprite>, kReserveTanks>& tanks);   // on the HUD or on the status page. @ 0x001E2FEC
    bool a_tank_flashes() const;
    void end_tank_flashes();                              // the screen's file has the flares shine. @ 0x004966CC
    void flash_tanks(float seconds);                      // @ 0x00498900
    void use_missile_tank();                              // @ 0x0048A420
    void use_aeion_tank();                                // @ 0x0048EB2C
    void fill_from_tank(float seconds);                   // @ 0x00498F50
    // In ingame_menu_weapons.cpp.
    void find_weapons();                                  // in the menu's start
    void step_weapon_groups(float seconds);               // @ 0x0049C12C
    void step_weapons(float seconds);                     // of 0x0044CC48
    // In ingame_menu_ammo.cpp.
    void write_ammo(size_t kind);
    void step_ammo(size_t kind, float seconds);           // @ 0x0047FBC4
    void settle_ammo(size_t kind);                        // @ 0x0047A188
    // In ingame_menu_counters.cpp.
    void find_counters();                                 // in the menu's start
    void write_metroids();
    void settle_counters();
    void step_counters(float seconds);
    // In ingame_menu_aeion.cpp.
    void draw_aeion(float has, float most, const Color& color, bool at_once);   // @ 0x0047A6C0
    void draw_aeion_before(float has, float shown, const Vector2& right);
    void draw_aeion_cost(const Vector2& right);
    void step_aeion(float seconds);                       // @ 0x00470CF8
    void step_aeion_back(float seconds);                  // @ 0x0048ACC0
    void settle_aeion();                                  // @ 0x0046D95C
    // The other states' own, in ingame_menu_question.cpp.
    void enter_play();                                    // @ 0x0044D00C
    void show_play();                                     // @ 0x00473710
    void show_map_alone();                                // @ 0x0047B374
    void leave_play();                                    // @ 0x0049EE4C
    void step_play(float);                                // @ 0x0044F90C
    void go_on();                                         // @ 0x00471570
    void leave_game(bool by_player);                      // to the title. @ 0x004512BC
    void ignore() {}                                      // @ 0x00453EC8, 0x00453ECC, 0x00472260
    // States 28 and 22, in ingame_menu_ending.cpp.
    void does_nothing() {}                                // @ 0x00471794, 0x0046FE1C
    void change_at_once(float) { end_change(); }          // @ 0x0048EDF0, 0x0048BF9C
    void step_after_ending(float);                        // @ 0x004762AC
    void enter_ending_message();                          // @ 0x0046B718
    void leave_ending_message();                          // @ 0x00454824
    void step_ending_message(float seconds);              // @ 0x004708A8
    void change_ending_message(float seconds);            // @ 0x00489928, 0x00485498
    void accept_ending_message();                         // @ 0x00473FC0
    void change_play_a(float) { end_change(); }           // @ 0x00478D20
    void change_play_b(float seconds);                    // @ 0x0047265C
    void enter_after_death();                             // @ 0x0046AB58
    void leave_after_death();                             // @ 0x00453FC0
    void step_after_death(float seconds);                 // @ 0x0046FE30
    void change_after_death_a(float seconds);             // @ 0x00487000
    void change_after_death_b(float seconds);             // @ 0x004806AC
    void accept_after_death();                            // @ 0x004720DC
    void enter_sure_to_leave();                           // @ 0x0044E194. Its other functions are those of states 19 and 20 as well
    void leave_sure_to_leave();                           // @ 0x0049FCD8
    void step_sure_to_leave(float seconds);               // @ 0x00450650
    void change_sure_to_leave_a(float seconds);           // @ 0x00477258
    void change_sure_to_leave_b(float) { end_change(); }  // @ 0x00474068
    void accept_sure_to_leave();                          // @ 0x004524D4
    void go_back_sure_to_leave();                         // @ 0x004525C0
    void go_to_question_before();
    // States 7, 3, 19 and 20, in ingame_menu_pause.cpp.
    void open_pause();                                    // in 0x00488C30
    void choose_pause_button(PauseButton which, bool at_once, bool accepted, bool up);   // @ 0x0048A04C
    void enter_pause();                                   // @ 0x0049EF60
    void show_her_map();                                  // again, as the menu closes. In 0x0049E4D0, 0x004506E0, 0x00489F44
    void leave_pause();                                   // @ 0x0049E4D0
    void step_pause(float seconds);                       // @ 0x0044DE58
    void change_pause(float seconds);                     // @ 0x00473C68, 0x00470468
    void accept_pause();                                  // @ 0x0044FA4C
    void go_back_pause();                                 // @ 0x0044FCAC
    void enter_options();                                 // @ 0x0044FDB8
    void leave_options();                                 // @ 0x0044E02C
    void step_options(float seconds);                     // @ 0x00452444
    void change_options(float seconds, float from_across, bool with_circle);
    void change_options_a(float seconds);                 // @ 0x00479E38
    void change_options_b(float seconds);                 // @ 0x00476F9C
    void accept_options();                                // @ 0x00454580
    void go_back_options();                               // @ 0x00454794
    void enter_restart_at_checkpoint();                   // @ 0x004549D4
    void enter_restart_at_save();                         // @ 0x0044D5B4
    void restart(bool at_save);                           // in 0x0044F90C, and @ 0x00451178
    // State 9, what she has, and its long text, in ingame_menu_status.cpp.
    void find_status();                                   // of on_start
    void enter_status();                                  // @ 0x004527C4
    void leave_status();                                  // @ 0x004506E0, 0x00489F44
    void step_status(float seconds);                      // @ 0x00455278
    void change_status_a(float seconds);                  // @ 0x0047F5E4
    void change_status_b(float) { end_change(); }         // @ 0x0047A644, 0x0049AD94, 0x0048BFD0, 0x0049C6E0
    void go_back_status();                                // @ 0x0046DA34, 0x00492CE4
    void accept_status();                                 // @ 0x0046DA24, 0x00492CD4, 0x00479364, 0x0049A2D8, all with 0x0046B510
    void show_page(bool abilities);                       // what both pages have in common
    void show_things(std::span<BigMenuButton> things, bool (*has)(size_t));
    void step_page(float seconds);
    void change_page(float seconds, float from_across);
    static float amount_she_has(const char* item);
    void show_items();
    void write_counts(bool whole_energy);
    void go_along_items(KeptInput way);                   // @ 0x0048F50C, 0x0048CB54, 0x00484814, 0x0048C390
    BigMenuButton* item_at(int32_t place) const;           // of the grid; null: none, or she hasn't it
    BigMenuButton* next_item(KeptInput way) const;        // null where the original finds none
    BigMenuButton* item_beyond(KeptInput way) const;      // ours alone, for then
    void choose_item(BigMenuButton& item);
    void go_by_one(bool forward);                         // ours alone: the D-pad's left and right on both pages
    void set_long_text(const char* key, bool at_once);    // @ 0x00476490
    void type_text(float seconds);                        // @ 0x00493374
    void end_typing();                                    // in it and in 0x0046B510
    void stop_typing();
    void blink_more_text(float seconds);                  // @ 0x004805B8
    // States 8, 11 and 12, in ingame_menu_abilities.cpp: her Aeion abilities, and both pages for what is new.
    void find_abilities();                                // of on_start
    BigMenuButtons ability_buttons();
    void enter_abilities();                               // @ 0x0048DFA4
    void show_abilities_page();
    void choose_at_once(BigMenuButton& ability);          // @ 0x00455430, and its text
    void choose_ability(BigMenuButton& ability);
    void go_to_ability(KeptInput way);                    // @ 0x00498078, 0x0049A9E8, 0x0049B034, 0x0049CCB0
    void step_abilities(float seconds);                   // @ 0x00491080, 0x00499D44
    void change_abilities_a(float seconds);               // @ 0x0049B198, 0x0049CA30
    void enter_new_ability();                             // @ 0x004967E4
    void leave_new_ability();                             // @ 0x00495178
    void enter_new_item();                                // @ 0x0047281C
    void leave_new_item();                                // @ 0x0047033C
    void go_back_from_new();                              // @ 0x0049A2E8, 0x00479374
    void settle_hud();                                    // of 0x0049E70C and 0x0049C84C, in ingame_menu_play.cpp
    // State 10, in ingame_menu_world_map.cpp: the map of the world, where an area is chosen.
    void enter_world_map();                               // @ 0x0046DFAC
    void leave_world_map();                               // @ 0x00455834
    void step_world_map(float seconds);                   // @ 0x004711A8
    void change_world_map_a(float seconds);               // @ 0x0048BD08
    void change_world_map_b(float) { end_change(); }      // @ 0x00486B40, 0x00479414
    void go_back_world_map();                             // @ 0x00476124, 0x0046B470
    void accept_world_map();                              // @ 0x00476088
    void choose_area(BigMenuButton& area, bool at_once);  // @ 0x0044EA68
    void go_along_areas(KeptInput way);                   // in 0x004796E4, 0x0048436C, 0x00484FD8, 0x00488A10
    void name_chosen_area();                              // of 0x0046DB44
    void place_her_on_map(const WorldMapArea& area);
    void glow_her_on_map(float seconds);
    // State 18, in ingame_menu_legend.cpp: what the map's signs mean.
    void enter_legend();                                  // @ 0x00451428
    void leave_legend();                                  // @ 0x0044F9FC
    void step_legend(float seconds);                      // @ 0x004540F8
    void change_legend_a(float seconds);                  // @ 0x0047BDB0
    void scroll_list(float seconds);                      // @ 0x0049CF8C
    void fade_under_bars();                               // ours alone: what of the list would lie under the menu's bars
    // State 26, in ingame_menu_ride.cpp.
    void enter_ride();                                    // @ 0x0046A354
    void leave_ride();                                    // @ 0x00453ED0
    void step_ride(float seconds);                        // @ 0x0046F7CC
    void step_elevator();                                 // in it
    void change_ride(float seconds);                      // @ 0x00486DC0, 0x00486DBC
    // What both questions do alike.
    struct Texts {
        const char *title, *info, *first, *second;
    };
    void show_question(const Texts& texts);
    void enter_yes_or_no(const Texts& texts);             // with "no" chosen
    void put_big_buttons_back();
    void step_buttons(float seconds, bool with_back);
    float step_change(float seconds);                     // how much of the state is seen now
    bool is_change_over() const;
    void move_bars(float shown);                          // the upper and the lower one
    void move_question(float shown, float from_across, bool with_circle);
};

// Ours: opens the page where the controls are set up. The program sets it if there is one.
extern std::function<void()> g_open_controls_page;
// Ours: opens the map with the cursor for the player's pins, over the pause menu. The program sets it with its map.
extern std::function<void()> g_open_pins_page;
// Ours: opens the page with the gift bags in place of amiibo's, and says whether it does. The program sets it, and the three below.
extern std::function<bool()> g_open_gift_page;
// Ours: what is there in place of what the original has for amiibo. Not set: all is as in the original. FIX (B), docs/gift-bags.md, "In place of amiibo".
struct GiftsNow {
    bool are_there = false;                           // else nothing says that there is anything
    bool are_won = false;                             // by playing: then the game's messages say so
    bool has_any = false;                             // then the button is lit, whether or not the level's script has unlocked amiibo's page
};
extern std::function<GiftsNow()> g_gifts_now;
extern std::function<void(CIngameMenu&)> g_dress_pause_menu;   // once a step, after the menu's own

// What the legend says under that sign, as a key of the game's texts; "???" while she doesn't know it, and null for one that isn't in it.
const char* legend_text_of(const StringId& sign);
inline constexpr const char* kUnknownSign = "???";
const char* legend_text_at(int number);              // of the sign at that place in it
int legend_number_of(const StringId& sign);          // its place in the legend, the same for a door's two halves; -1: it isn't in it, 0: Samus

// Makes the pause menu under the menus' root and keeps it in `menu`. @ 0x00250CAC
void make_ingame_menu(ObjectRef& menu);

// While a level is played; without the menus, as in tests, there is none, and these do nothing. 0x00251C84, 0x0024EFA0
void make_menu_of_play(ObjectRef& menu);
void take_away_menu_of_play(ObjectRef& menu);
// For the player's end.
void rest_menu_of_play(const ObjectRef& menu);
void play_with_hud_again(const ObjectRef& menu);
void cover_upper_screen(const ObjectRef& menu, const Color& color);
bool ask_whether_to_go_on(const ObjectRef& menu);         // false: there is no menu that could ask

// Another seal is in use, or none, or it has got more: the menu of play counts, and the map shows it. @ 0x00478138
void tell_of_seal(bool map_too);
void tell_of_metroids();                                  // show_metroids() of that menu

}  // namespace msr::game
