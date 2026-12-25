#include "game/menus/main_menu_calls.h"

#include <cstdio>

#include "game/script/report.h"

namespace msr::game {

void report_menu_call(uint32_t function, const std::string& with) {
    char address[16];
    std::snprintf(address, sizeof address, "0x%06X", unsigned(function));
    script::report(script::Report::kMenuNotPorted, address, with, function);
}

void play_menu_sound(const char* file) { report_menu_call(0x16C948, file); }
void fill_gallery_numbers(CLowerScreenMenu&) {}
void choose_menu_music(bool, bool) {}
void show_menu_from_outside() {}
void go_into_menu() {}
void animate_model(const char*, const StringId&) {}
void switch_model(const char*, bool) {}
bool reader_rests() { return true; }
void step_reader(float) {}
void stop_reader() {}

}  // namespace msr::game
