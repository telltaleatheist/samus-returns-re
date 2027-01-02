// The player's one settings file, settings.toml. docs/config.md, "Settings".
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "platform/input/controls.h"
#include "platform/text/strings.h"

namespace msr {

// Where the window with a message that teaches the player something stands, in whole percents. The original's place as it is here.
struct MessagePlace {
    int across = 0, down = 0;   // moved from there, by parts of the view
    int size = 100;             // of its own size
};

// The map over the game's view, ours: a small one while playing, and the whole one on the map's button. In whole percents; docs/config.md has the bounds.
struct MapSettings {
    bool small = true;                            // the small one is there
    int small_width = 30, small_height = 34;      // of the view
    int small_across = 2, small_down = 3;         // from its right and upper edges
    int small_zoom = 110;                         // of the squares as large as on the 3DS
    int small_ground = 55;                        // how much its background hides
    int small_behind = 40;                        // how much of it is left while a creature that fights her is behind it; 100: it never gives way
    int whole_width = 92, whole_height = 90;
    int whole_zoom = 160;                         // the largest that it gets to fill its place
    int whole_ground = 88;
    int cursor_zoom = 60;                         // the least that the whole one's squares are, to point at them
    int zoom_most = 240;                          // the largest that they get as the player zooms in
    int cursor_speed = 12;                        // squares a second while a direction is held
    int cursor_fast = 30;                         // the same by the second stick
    int list_height = 6;                          // of a row of the pins' list
};

// One view in place of the 3DS's two screens, ours. In whole percents of the view's height, if nothing else is said.
struct ViewSettings {
    bool full_screen = false;              // the window is over the whole screen
    bool one = true;                       // false: the two screens, one below the other
    bool wide = true;                      // with one view: 16 to 9, with more of the world at the sides; false: the 3DS's 5 to 3
    bool hud = true;                       // energy, missiles and Aeion are seen
    bool new_hud = true;                   // by ours, [new_hud], in place of the 3DS's
    int hud_size = 75;                     // of the size that they have on the 3DS
    int hud_across = 1, hud_down = 2;      // from the view's upper left corner, in percent of its width and height
    int menu_size = 100;                   // how high the lower screen's menus are
    int menu_ground = 70;                  // how much of the view is hidden under them
    int title_down = 82;                   // where the middle of the title's line is, from the view's upper edge
    int skip_down = 88;                    // where the middle of the line that says that START skips a cutscene is
    int image_bar = 25;                    // how long the bar over an image of the gallery stays, in tenths of a second; 0: always
    int ride_size = 45;                    // how high the map of the world is as an elevator rides
    int ride_across = 2, ride_down = 3;    // from the view's right and upper edges
    int ride_ground = 55;                  // how much its background hides
    bool own_programs = true;              // drawn finer than on the 3DS, each kind of surface has a program of its own on the graphics card
    bool sharp_letters = true;             // what the game writes is drawn from Jura, as fine as the window is
    int sharpness = 0;                     // pixels for each point of the 3DS's screens, across and down; 0: as many as fill the window
};

// What Samus has, drawn by us (docs/new-hud.md).
struct NewHudSettings {
    int size = 80;                         // of the design's
    int across = 2, down = 3;              // from the view's left edge, and from its upper and lower one, in percent of its width and height
    bool motion = true;
    int behind = 35;                       // how much of a corner is left while she or a creature is behind it, in percent
    int low_energy = 30;                   // without a full tank, and below this, the digits pulse
    int map_width = 16, map_height = 15;   // of the small map in the upper right corner, in percent of the view: these stand in place of [map]'s
    int map_zoom = 67;                     // of its squares
    int map_ground = 50;
    // Red, green and blue, two hexadecimal digits each.
    uint32_t text = 0xffffff, ground = 0x12081a, tank = 0xff6bd6, aeion = 0xffb52e, aeion_end = 0xfff07a, spent = 0xff4b63, full = 0xffe98a, chosen = 0xffd34d, low = 0xff2a3c;
    uint32_t missiles = 0xff8fa0, super_missiles = 0x8dff9a, power_bombs = 0xffd34d, metroids = 0x9fe0ff, dna = 0xc6f24e;
    uint32_t power_beam = 0xffd34d, ice_beam = 0x7fe3ff, wave_beam = 0xc58bff, spazer_beam = 0xff9d4d, plasma_beam = 0x7dff6a, grapple_beam = 0x5ab4ff;
};

// How the game's sound comes out.
struct SoundSettings {
    int ahead = 70;                           // so much is mixed before it is heard, in milliseconds
    int all = 100, music = 100, effects = 100;   // how loud, in percent of the game's own
};

// How the gifts that the original has for amiibo are had (docs/gift-bags.md).
enum class GiftSetting { kNone, kPlay, kAll };   // as the original without a figure; won by playing; all open

struct Settings {
    std::string dump;   // [game] dump: the player's dump, "" when none is chosen
    int language = 1;   // [game] language, by the number the 3DS has for it: 1 is English
    std::string added_language;   // or a column of the player's own texts; what that lacks is in English
    ControlSettings controls;   // [keyboard] and [gamepad]
    bool vsync = true;          // [video] vsync: each picture waits for the screen's refresh
    bool bloom = true;          // [video] bloom: bright things glow, as in the original
    MessagePlace messages;      // [messages]
    MapSettings map;            // [map]
    ViewSettings view;          // [view]
    NewHudSettings new_hud;     // [new_hud]
    SoundSettings sound;        // [sound]
    GiftSetting gifts = GiftSetting::kPlay;   // [gifts] bags
};

// Reads the file, writing the commented default one first when there is none. What is wrong in it goes to `problems`,
// and each setting it doesn't give, or gives wrongly, keeps its default. `path` is UTF-8. `more_languages`: names that
// [game] language may have besides the game's.
Settings load_settings(const std::string& path, std::vector<Message>* problems, const std::vector<std::string>& more_languages = {});

// As the setup menu is closed, so that it doesn't ask again: [keyboard] with these keys, if the file has no such table, and one with its name for each of
// these gamepads (by SDL's GUID) that has none. Every other line stays as it is. False when the file can't be read or written.
bool remember_asked(const std::string& path, const ControlSettings::Names& keys, const std::map<std::string, std::string>& gamepads);

// Changes [sound] all, music and effects where the file says otherwise, and leaves every other line and comment as it is. False when the file can't be read or written.
bool remember_loudness(const std::string& path, const SoundSettings& sound);

// The same for [gifts] bags.
bool remember_gifts(const std::string& path, GiftSetting gifts);

// The same for [view] full_screen, sharpness, new_hud, sharp_letters and wide.
bool remember_view(const std::string& path, const ViewSettings& view);

// The file as a new player has it, but for [game] dump and language, which stay. False when it can't be read or written; it is then as it was.
bool reset_settings(const std::string& path);

// Changes [game] dump in the file and leaves every other line and comment as it is. False when the file can't be read
// or written; it is then as it was.
bool remember_dump(const std::string& path, const std::string& dump);

}  // namespace msr
