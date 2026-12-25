// What the main menu calls that isn't ported yet: each does nothing, or as little as the menu can't do without, and moves to
// its own file when it is. What a player misses by each: docs/menus.md, "What the title still misses".
#pragma once
#include <cstdint>
#include <string>

#include "game/base/string_id.h"

namespace msr::game {

class CLowerScreenMenu;

// Tells the log of one that isn't ported, by its address in the original; `with` is for the tests: what it was given.
void report_menu_call(uint32_t function, const std::string& with = {});

void fill_gallery_numbers(CLowerScreenMenu& menu);   // 0x004DC018, 0x004DF0FC, 0x004E070C
void play_menu_sound(const char* file);               // 0x0016C948
void choose_menu_music(bool on, bool at_title);      // 0x004C1570 with those and 1
void show_menu_from_outside();                       // 0x004C5C04 with the camera of 0x00755A8C
void go_into_menu();                                 // 0x004C5C04 with the camera of 0x00755A90
void animate_model(const char* entity, const StringId& animation);   // 0x001C5E0C finds the entity, 0x001E1FF8
void switch_model(const char* entity, bool on);       // 0x001B9B64, on what 0x001C5E0C finds

// An object at 0x006B37C4 that only the amiibo reader's part of the menu was seen to use. What it is isn't checked.
bool reader_rests();                                 // its bytes +0x00 and +0x530 are 0
void step_reader(float seconds);                     // 0x0015197C
void stop_reader();                                  // its first byte to 1, then 0x00523790 on +0x04

}  // namespace msr::game
