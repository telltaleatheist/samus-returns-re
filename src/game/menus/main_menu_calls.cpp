#include "game/menus/main_menu_calls.h"

#include <cstdio>

#include "game/script/report.h"

namespace msr::game {

namespace {

void note(uint32_t function, const std::string& with) {
    if (on_menu_call) on_menu_call(function, with);
}

}  // namespace

void report_menu_call(uint32_t function, const std::string& with) {
    char address[16];
    std::snprintf(address, sizeof address, "0x%06X", unsigned(function));
    script::report(script::Report::kMenuNotPorted, address, with, function);
}

void play_menu_sound(const char* file) { report_menu_call(0x16C948, file); }
void fill_gallery_numbers(CLowerScreenMenu&) {}

bool start_typing_sound() {
    report_menu_call(0x16C948, "gui/hud_typingtext.wav 0.5 over and over");   // of 0x00755A5C
    return true;
}

void stop_typing_sound() { note(0x1B237C, ""); }

void choose_menu_music(bool on, bool at_title, bool with_tune) {
    note(0x4C1570, std::to_string(on) + " " + std::to_string(at_title) + " " + std::to_string(with_tune));
}

void play_menu_tune(const char* name) { note(0x1B5CB0, name); }

void play_menu_camera(const MenuCamera& camera) {
    char numbers[64];
    std::snprintf(numbers, sizeof numbers, " %g %g %d %d ", camera.into_factor, camera.into_seconds, camera.loops, camera.at_once);
    note(0x4C5C04, camera.file + std::string(numbers) + camera.at_end);
}

void animate_model(const char* entity, const StringId& animation) { note(0x1E1FF8, entity + std::string(" ") + animation.c_str()); }
void switch_model(const char* entity, bool on) { note(0x1B9B64, entity + std::string(" ") + std::to_string(on)); }
bool reader_rests() { return true; }
void step_reader(float) {}
void stop_reader() {}

}  // namespace msr::game
