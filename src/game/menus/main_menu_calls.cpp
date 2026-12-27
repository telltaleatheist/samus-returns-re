#include "game/menus/main_menu_calls.h"

#include <cstdio>
#include <utility>

#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/script/arguments.h"
#include "game/script/report.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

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

void LoopedMenuSound::play(const char* file, float loudness) {
    char as_text[16];
    std::snprintf(as_text, sizeof as_text, "%g", double(loudness));
    if (std::exchange(m_plays, true)) note(0x19BB6C, as_text);
    else report_menu_call(0x16C948, std::string(file) + " " + as_text + " over and over");
}

void LoopedMenuSound::play_at(const char* file, float pitch) {
    char as_text[16];
    std::snprintf(as_text, sizeof as_text, "%g", double(pitch));
    if (std::exchange(m_plays, true)) note(0x19BC68, as_text);
    else report_menu_call(0x16C948, std::string(file) + " 1 over and over at " + as_text);
}

void LoopedMenuSound::fade() {
    if (std::exchange(m_plays, false)) note(0x1E490C, "0.25");
}

void LoopedMenuSound::stop() {
    if (std::exchange(m_plays, false)) note(0x1B237C, "");
}

void choose_menu_music(bool on, bool at_title, bool with_tune) {
    note(0x4C1570, std::to_string(on) + " " + std::to_string(at_title) + " " + std::to_string(with_tune));
}

void play_menu_tune(const char* name) { note(0x1B5CB0, name); }

void play_menu_camera(const MenuCamera& camera) {
    char numbers[64];
    std::snprintf(numbers, sizeof numbers, " %g %g %d %d ", camera.into_factor, camera.into_seconds, camera.loops, camera.at_once);
    note(0x4C5C04, camera.file + std::string(numbers) + camera.at_end);
    CCameraComponent* const part = g_game ? game_camera(game_entities()) : nullptr;
    if (!part) return;
    script::Properties options;
    const auto set = [&](const char* name, script::Properties::Held value) { options.set(StringId(name), std::move(value)); };
    set("AnimID", std::string("CameraINTRO"));
    set("Duration", -1.0f);
    set("EndCallback", std::string(camera.at_end));
    set("ExitInterpStoringValues", true);
    set("ExitInterpTime", 0.0f);
    set("ExitWantsToForceEntitiesInFOV", false);
    set("HideGUI", false);
    set("IniFrame", int32_t{0});
    set("InitInterpFactor", camera.into_factor);
    set("InitInterpTime", camera.into_seconds);
    set("InvertAng", false);
    set("InvertSide", false);
    set("LoopAnim", camera.loops);
    set("RawChange", camera.at_once);
    set("ReplaceCurrentCameraAnimation", true);
    set("ResetInterpOnPossess", false);
    set("StartCallback", std::string());
    set("UpdateGoalParamsOnExitInterpolation", true);
    part->play_file(options, StringId(camera.file));
}

void animate_model(const char* entity, const StringId& animation, bool again, bool only_in_play) {
    note(0x1E1FF8, entity + std::string(" ") + animation.c_str());
    const CEntity* const its = g_game ? game_entities().find(StringId(entity), EntityLists::kAsScripts) : nullptr;
    if (!its || (only_in_play && !(its->on && its->in_play()))) return;
    if (CAnimationComponent* const part = animation_of(*its)) part->play(animation, -1.0f, again ? kAgain : 0);
}

void switch_model(const char* entity, bool on) {
    note(0x1B9B64, entity + std::string(" ") + std::to_string(on));
    if (CEntity* const its = g_game ? game_entities().find(StringId(entity), EntityLists::kAsScripts) : nullptr) its->turn(on);
}

bool reader_rests() { return true; }
void step_reader(float) {}
void stop_reader() {}

}  // namespace msr::game
