// What the main menu asks of the rest of the game: the scene behind it, and what isn't ported yet, which does nothing, or as little as the
// menu can't do without. What a player misses by that: docs/menus.md, "What the title still misses".
#pragma once
#include <cstdint>
#include <string>

#include "game/base/string_id.h"
#include "game/sound/sound_id.h"

namespace msr::game {

// Tells the log of one that isn't ported, by its address in the original; `with` is for the tests: what it was given.
void report_menu_call(uint32_t function, const std::string& with = {});

void play_menu_sound(const char* file, float loudness = 1);             // 0x0016C948
bool start_typing_sound();                           // 0x0016C948, over and over and at half its loudness; whether it plays. One at a time
void stop_typing_sound();                            // 0x001B237C
// A sound that goes on until it is stopped.
class LoopedMenuSound {
 public:
    void play(const char* file, float loudness);     // or only as loud as that, if it plays. 0x0016C948, 0x0019BB6C
    void keep_pitch();                               // whatever that of all others is. 0x0059774C
    void play_at(const char* file, float pitch, float fade_in = 0);   // or only at that pitch, if it plays. 0x0016C948, 0x0019BC68
    void set_pitch(float pitch);                     // if it plays. 0x0019BC68
    void stop();                                     // 0x001B237C
    void fade(float seconds = 0.25f);                // stops within that time. 0x001E490C

 private:
    sound::SoundId m_sound = 0;
};
void choose_menu_music(bool on, bool at_title, bool with_tune = true);   // 0x004C1570
// The gallery's images: the noises behind the menu are hushed, or go on. Inline in 0x004C1740; 0x004D97A4
void quiet_menu_surroundings(bool on);
void play_last_image_tune();                         // 0x001B5CB0, over a second
void play_menu_tune(const char* name);               // 0x001B5CB0
void end_menu_music(float seconds);                  // 0x00172CA4
// The gallery's music, each in place of the one before within that time.
void play_gallery_track(const char* name, float seconds);   // 0x001B5CB0
void end_gallery_track(float seconds);               // 0x00172CA4: what waits comes then

// The way of the camera through the scene behind the menu, in a file; the names are those of the values that go with it.
struct MenuCamera {
    const char* file;
    const char* at_end;       // "EndCallback", a script's function
    float into_factor;        // "InitInterpFactor"
    float into_seconds;       // "InitInterpTime"
    bool loops, at_once;      // "LoopAnim", "RawChange"
};
constexpr MenuCamera kOutsideCamera{"actors/props/menu_samus/cameras/exterior.bccam", "", 10, 0, true, true};   // of 0x00755A8C
constexpr MenuCamera kEnterCamera{"actors/props/menu_samus/cameras/enter.bccam", "s010_cockpit.PlayInteriorCameraAnimation", 10, 0, false, true};   // of 0x00755A90
constexpr MenuCamera kZoomCamera{"actors/props/menu_samus/cameras/zoom.bccam", "", 1, 1, false, false};         // of 0x00755A94
void play_menu_camera(const MenuCamera& camera);     // @ 0x004C5C04
// An action of one of the models behind the menu, over in its own time. `again`: also when it is the one at play. Inline where it is asked for.
void animate_model(const char* entity, const StringId& animation, bool again = true, bool only_in_play = false);
void switch_model(const char* entity, bool on);       // there or not. Inline in 0x004CBA04

// Told of each of the calls above that is known in full, whether or not it does something yet: a test compares them.
inline void (*on_menu_call)(uint32_t function, const std::string& with) = nullptr;

// An object at 0x006B37C4 that only the amiibo reader's part of the menu was seen to use. What it is isn't checked.
bool reader_rests();                                 // its bytes +0x00 and +0x530 are 0
void step_reader(float seconds);                     // 0x0015197C
void stop_reader();                                  // its first byte to 1, then 0x00523790 on +0x04

}  // namespace msr::game
