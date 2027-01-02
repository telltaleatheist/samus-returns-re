// The one object that holds what the game is doing: its mode, the scenario, the players, the saved data, slow motion.
// docs/game-object.md. Members whose class isn't ported are left out and say so; one named after its offset isn't
// understood.
#pragma once
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/engine/blackboard.h"
#include "game/engine/easing.h"
#include "game/engine/fades.h"
#include "game/engine/game_modes.h"
#include "game/engine/listeners.h"
#include "game/input/input_listener.h"
#include "game/world/player_change.h"

namespace msr::script {
struct SlowMotionValues;
}

namespace msr::game {

class CEntity;
class CPlayerInfo;
class EntityLists;

struct ItemChange {
    uint32_t item;                             // by its name's hash
    float amount;                              // that there is now
};

// FIX (A): what the original's constructor leaves unset (+0x310, +0x314, +0x36C, +0x74C, +0x1841, +0x1844) starts at 0.
class GameObject {
 public:
    static constexpr uint32_t k3dsSize = 0x18C8;

    GameObject();                                                    // @ 0x0010DF68
    ~GameObject();                                                   // @ 0x0010EBC8
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    void start();                                                    // @ 0x0010D6B8
    void end();                                                      // @ 0x0010D594, before the destructor
    void step(float delta);                                          // @ 0x0010C688

    // The mode changes at one place in the step. Asking twice keeps the last; what is asked for while a mode leaves is lost.
    void ask_for_mode(const String& name);                           // @ 0x0012F7C8
    void take_back_mode_request();                                   // @ 0x0026FA00
    void change_mode();                                              // @ 0x001302DC
    GameMode* find_mode(const String& name) const;                   // @ 0x001A5608
    // The next step begins to load it (take_scenario_request). In scenario_request.cpp. @ 0x00143918
    void ask_for_scenario(const String& level, const String& scenario, const String& start_point, const StringId& player_name,
                          uint8_t fade_in, const String& a5C, const String& camera);
    bool is_paused() const { return m_mode && m_mode->is_paused(); }   // 0x001406A0
    void set_free_camera_stops_time(bool stops);                     // @ 0x0026E894: pauses or goes on with it

    // Slow motion. Each of the first three ends what was going on, script function included.
    void ease_speed(float speed, float seconds);                     // @ 0x001809DC
    void set_speed_for(float speed, float seconds);                  // @ 0x0026C6BC, 0 or less: until changed
    void ease_speed_for(float speed, float seconds, const StringId& curve);   // @ 0x0026DB9C
    // Takes the values over; `kinds` has a letter for each.
    void call_at_slow_motion_end(const char* function, const char* kinds, script::SlowMotionValues* values);   // @ 0x0026E910
    void end_slow_motion();                                          // @ 0x00143A60
    void keep_speed();                                               // @ 0x0026BEE0: and goes on at full speed
    void give_back_speed();                                          // @ 0x0026CD94
    // While a menu is open. Asking for what is so already does nothing. In menu_modes.cpp.
    void fade_sound_for_menu(bool fades);                            // @ 0x00270AB0
    void show_phase_displacement(bool shown);                        // @ 0x00271724, the look of slowed time, when it is slowed

    // The four boards from +0x4A8 on, by the original's number. The fourth is what is set aside before a boss (docs/checkpoints.md).
    enum class Kept : uint32_t { kNow, kCheckpoint, kSaved, kFourth };
    Blackboard& kept(Kept which);
    // What the game is now goes into a board to come back to. In checkpoint.cpp, with the next three.
    struct Keeping {
        bool same_too = true;                                        // though the last one had the same key
        bool all = false;                                            // every section, not only what changed
        bool writes = true;                                          // where the player is and what the level has, first
        Kept from = Kept::kNow, to = Kept::kCheckpoint;
    };
    // `key` names the checkpoint; without a start point it is the nearest to the player. "[MANTAIN]" for one of them: it stays as it is.
    // False: it was the same. @ 0x001802E0
    bool keep(const String& key, const String& start_point, const Keeping& how);
    // A file's profile without anything in it: every board is emptied, and the settings are the script's. @ 0x0026D13C, with 1 and 0
    void begin_profile(const String& name);
    void keep_new_game();                                            // @ 0x00228314, 0x0026C330 with 2
    // As keep, and then into the player's file. `finished` is told in a later step; false: nothing is written. @ 0x0026F074
    bool save(const String& key, const String& start_point, bool same_too, std::function<void(bool)> finished);
    bool write_save(std::function<void(bool)> finished);             // the last save and the profile, all of both
    // The file is one whose game was finished, from here on and in its files. The game now isn't saved: going on with the file goes on from its last save.
    void save_as_finished();                                         // @ 0x0022FFB8, 0x0026C330 with 1
    bool is_finished();                                              // @ 0x0026E080
    void set_in_profile(const char* setting);                        // to true, in its SETTINGS
    void set_in_profile(const std::string& setting, int32_t value);
    void save_profile();                                             // that alone; the last save stays as the file has it. @ 0x0026C330 with 0
    // Every board is emptied, and the profile's is the file's; `with_save`: the last save, too. @ 0x0026C11C
    bool read_profile_file(const String& name, bool with_save = false);
    void profile_is_read(bool good, bool with_save);                 // what comes of it. @ 0x0026FFB4
    void start_over(const String& name);                             // as begin_profile, but what the file has of the profile stays. In 0x004A94C0
    bool erase_file(const String& name);                             // a file's saves are set aside; false: they are as they were. @ 0x0026D2C4
    bool copy_file(const String& from, const String& to);            // the same of a copy; what `to` had is set aside. @ 0x0026BF10
    bool go_on_from_save();                                          // the next step loads the level of the profile's last save. @ 0x0026FA3C
    void go_on_from_saved_board();
    void restart_from_checkpoint();                                  // as the player left it. @ 0x0027067C
    void restart_from_save();                                        // the last one, as the game has it; no file is read or written. @ 0x00270CB8
    void go_back_to_checkpoint();                                    // the next step loads its level. @ 0x00270138
    void add_blackboard_section(const StringId& scenario, const StringId& section);   // @ 0x0027155C
    static StringId blackboard_section_of(const StringId& scenario);                  // its own name when it was given none. @ 0x001BB780
    // Each scenario's section in the blackboards. The original has two arrays at +0x728.
    static std::vector<std::pair<StringId, StringId>> s_blackboard_sections;

    // The modes, in the order they were added. The original has a linked list of them at +0x268.
    static std::vector<GameMode*> s_modes;

    // +0x000 not kept, 24 bytes: a list, of entities (?), 0x232DE8
    EntityLists* m_entities = nullptr;         // ours alone: made when first needed (game_steps.cpp). It has what is said to be in it below
    // +0x018 not kept, 28 bytes: the entities stepped each step, 0x12D8BC: in m_entities
    // +0x034 not kept, 160 bytes: who steps the enemies, 0x125940: in m_entities
    // +0x0D4 not kept, 28 bytes: the entities that aren't stepped, 0x12D8BC: in m_entities
    // +0x0F0 not kept, 16 bytes: handles of the first, second, a third and the present player, 0x1C310C: the last is in m_entities
    CPlayerInfo* m_player_info = nullptr;      // ours alone: the object at +0x100, 0x115B40, made when first needed. What else of it ours has is here below
    // +0x100 not kept, 36 bytes: the two button layouts (input/button_layout.h): in m_player_info
    int32_t m_waters = 0;                      // +0x124, that the player is in: world/player_in_water.h
    int32_t m_slowed_by = 0;                   // +0x128, how many places slow the player, which with a Gravity Suit none does
    bool m_chest_is_under = false;             // +0x12C, in one of either
    bool m_ears_are_under = false;             // +0x12D, and those too
    bool m_edges_hold = true;                  // +0x12E, Samus can hang on edges; triggers of a level that harm switch it off (0x001F2A60)
    // +0x12F not kept, 25 bytes: who holds the player: in m_player_info
    int32_t m_metroids_after_her = 0;          // +0x148, larvae that have seen her (0x0036A338), for the sign for a Metroid nearby
    bool m_wind = false;                       // +0x14C, the roar of the Metroid Queen blows the player to the right: world/held_player.h
    float m_wind_for = 0;                      // +0x150, seconds
    // +0x154 not kept, 64 bytes: the same as before it
    // +0x194 not kept, 192 bytes: the entities that are deleted, leave and come, 0x15AEA8: in m_entities
    String m_previous_mode{""};                // +0x254
    // +0x268 not kept, 24 bytes: the list of modes: s_modes
    GameMode* m_mode = nullptr;                // +0x280
    ScenarioRequest m_request;                 // +0x284
    bool m_mode_is_asked_for = false;          // +0x2F8
    String m_mode_asked_for{""};               // +0x2FC
    uint32_t m_unload = 0;                     // +0x310, what to unload on leaving, as bits
    uint8_t m_unload_packs = 0;                // +0x314, 0 to 2
    // +0x318 not kept, 4 bytes: the scenario, 0x130790: what is ported of it is in m_entities
    StringId m31C;                             // +0x31C
    StringId m_level;                          // +0x320
    StringId m_scenario;                       // +0x324
    bool m328 = false;                         // +0x328
    String m_data_path{""};                    // +0x32C
    float m_free_camera_step = 0x1.111112p-5f; // +0x340, 1/30: a step's length while the free camera stops time
    Easing m_speed_easing;                     // +0x344
    float m370 = 1.0f;                         // +0x370
    float m_speed = 1.0f;                      // +0x374
    float m378 = 0.0f;                         // +0x378
    float m_slow_seconds_left = 0.0f;          // +0x37C
    float m_ease_back_seconds = 0.0f;          // +0x380
    String m_slow_end_function{""};            // +0x384
    String m_slow_end_kinds{""};               // +0x398, a letter for each argument
    script::SlowMotionValues* m_slow_end_values = nullptr;   // +0x3AC, that function's arguments
    float m_time_played = 0.0f;                // +0x3B0
    // +0x3B4 not kept, 92 bytes: the save or load being done, 0x116CB0: in saving.h
    // +0x410 not kept, 4 bytes: a handle, the camera entity, 0x144CE8: in m_entities
    String m_profile{""};                      // +0x414
    Blackboard m_profile_board;                // +0x428
    Blackboard m_board;                        // +0x4A8, the game now
    Blackboard m_checkpoint_board;             // +0x528
    Blackboard m_saved_board;                  // +0x5A8, the last save
    Blackboard m628;                           // +0x628
    Blackboard m_volatile_board;               // +0x6A8, emptied with the scenario
    // +0x728 not kept, 28 bytes: each scenario's blackboard section: s_blackboard_sections
    MenuFade m_menu_fade;                      // +0x744
    ScreenFade m_first_fade{-25000, false};    // +0x75C
    float m784 = 0.0f;                         // +0x784
    float m_fade_in_seconds = -1.0f;           // +0x788, asked for by a script; -1: not
    ScreenFade m_second_fade{-20000, true};    // +0x78C, the one that steps in a pause too
    TransitionFade* m_transition_fade = nullptr;   // +0x7B4, made at the start
    bool m_transition_fades = true;            // +0x7B8
    bool m_ai_is_on = true;                    // +0x7B9
    // +0x7BC not kept, 24 bytes: a list of texts, 0x1445DC
    InputListener m_input;                     // +0x7D8
    bool m_scenario_is_loading = false;        // +0x1340
    // +0x1344 not kept, 48 bytes: the camera's presets: g_camera_presets (camera_presets.h)
    float m_kept_speed = 1.0f;                 // +0x1374
    bool m1378 = false;                        // +0x1378
    bool m1379 = false;                        // +0x1379
    bool m137A = false;                        // +0x137A
    // +0x137C not kept, 24 bytes: a list, 0x10DF68
    bool m1394 = false;                        // +0x1394
    bool m1395 = false;                        // +0x1395
    uint32_t m1398 = 0;                        // +0x1398
    bool m139C = false;                        // +0x139C
    bool m_recovery_is_off = false;            // +0x139D
    bool m_skip_recovery_once = false;         // +0x139E
    bool m139F = false;                        // +0x139F
    bool m13A0 = false;                        // +0x13A0
    uint32_t m13A4 = 0;                        // +0x13A4
    uint32_t m13A8 = 0;                        // +0x13A8
    // +0x13AC not kept, 24 bytes: an array, 0x12CF3C
    bool m13C4 = false;                        // +0x13C4
    bool m13C5 = false;                        // +0x13C5
    float m_motion_blur = 1.0f;                // +0x13C8
    bool m13CC = true;                         // +0x13CC
    bool m13CD = false;                        // +0x13CD
    // +0x13D0 not kept, 484 bytes: the level's blocks (world/blocks.h), and other objects of 0x12195C
    // +0x15B4 not kept, 568 bytes: who listens to what the player does, 0x2A9680: ours has the seven groups below
    Listeners<> m_burst_listeners;             // ours alone: for +0x15B4, the Beam Burst begins or ends
    Listeners<> m_second_gun_listeners;        // ours alone: for +0x15BC, she readied a secondary gun or put it away
    Listeners<> m_gun_listeners;               // ours alone: for +0x160C, another gun of hers fires from now on
    Listeners<bool> m_hit_listeners;           // ours alone: for +0x174C, a hit took energy from who plays; given whether it is one that she doesn't react to
    Listeners<> m_life_listeners;              // ours alone: for +0x16AC, the energy of who plays has changed
    Listeners<> m_aeion_listeners;             // ours alone: for +0x16FC, the Aeion of who plays has changed
    Listeners<const ItemChange&> m_item_listeners;   // ours alone: for +0x179C, what the one who plays has has changed
    Handle<CEntity> m_power_bomb;              // +0x17EC, the last one that she laid, while it is there
    // +0x17F0 not kept, 4 bytes: a handle, for the AI's tools
    StringId m17F4;                            // +0x17F4: the group that made the boss who is fought, for the music
    StringId m17F8;                            // +0x17F8: its kind. 0x26DAE0
    ObjectRef m_menu_of_play;                  // +0x17FC, a CIngameMenu. 0x001A4D30
    bool m1800 = false;                        // +0x1800, the level that is there was asked for as a reload
    bool m1801 = false;                        // +0x1801
    bool m1802 = false;                        // +0x1802
    bool m_was_finished_before = false;        // +0x1803, this file, before Ridley was beaten: only then can the credits be skipped
    bool m_free_camera_stops_time = false;     // +0x1804
    float m1808 = 0.0f;                        // +0x1808
    uint32_t m180C = 0;                        // +0x180C
    // +0x1810 not kept, 44 bytes: a map, the cameras that scripts make (make_script_camera)
    float m_ear_distance = 0x1.47ae14p-1f;     // +0x183C, 0.64: how far the ear is from the camera toward the player
    bool m_menu_fades_sound = false;           // +0x1840
    bool m_sound_is_paused = false;            // +0x1841
    float m_volume_before = 0.0f;              // +0x1844
    PlayerChange m_change = PlayerChange::kNone;   // +0x1848, asked for and not made yet: player_change.h
    StandsUp m_change_how = StandsUp::kNothing;    // +0x184C
    StringId m_change_action;                  // +0x1850
    bool m_change_to_place = false;            // +0x1854
    bool m_change_is_forced = false;           // +0x1855
    bool m_change_tries_both = false;          // +0x1856
    // +0x1858 not kept, 1 byte: the player is being stepped: in m_entities
    bool m_fusion = false;                     // +0x1859
    bool m_fusion_is_forced = false;           // +0x185A
    bool m_hard = false;                       // +0x185B
    bool m_hard_is_forced = false;             // +0x185C
    float m_game_time = 0.0f;                  // +0x1860, in seconds; stands still in a pause
    // +0x1864 not kept, 72 bytes: three lists (?), 0x10EBC8
    // +0x18AC not kept, 24 bytes: a list of cutscenes to have loaded by the next step, 0x15CD1C

 private:
    void go_back_to(Kept which);               // @ 0x0027023C
    void take_input();                         // @ 0x00115EF8
    bool take_scenario_request();              // the end of 0x0010C688. False: the step ends there
    void add_mode(GameMode* mode);             // @ 0x0012DD68
};

extern GameObject* g_game;   // @ 0x0076F314
extern std::function<void(Blackboard& saved)> g_before_finished_save;   // ours: may add to the last save as its game was finished, before it is written once more

// What others ask of it, there or not.
float game_speed();                // its +0x374
bool scenario_is_loading();        // @ 0x001300C8, which the scripts know as IsLoadingScenario
void step_game(float delta);
bool game_is_paused();             // @ 0x001406A0, which the scripts know as IsGamePaused
bool free_camera_stops_time();     // its +0x1804
bool pause_lets_drawing_move();    // its mode's vtable +0x24

}  // namespace msr::game
