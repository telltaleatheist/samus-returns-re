#include "game/menus/main_menu_calls.h"

#include <cstdio>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/script/arguments.h"
#include "game/script/report.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/surrounding_sounds.h"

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

namespace {

sound::SoundId typing_sound = 0;

std::string as_text(float number) {
    char text[16];
    std::snprintf(text, sizeof text, "%g", crt::to_f64(number));
    return text;
}

sound::Effect menu_effect(const char* file, float loudness, bool repeats) {
    sound::Effect effect;
    effect.file = StringId(file), effect.volume = loudness, effect.group = sound::kMenus, effect.repeats = repeats;
    return effect;
}

}  // namespace

void play_menu_sound(const char* file, float loudness) {
    note(0x16C948, loudness == 1 ? file : file + (" " + as_text(loudness)));
    begin_sound(menu_effect(file, loudness, false));
}

bool start_typing_sound() {
    note(0x16C948, "gui/hud_typingtext.wav 0.5 over and over");   // of 0x00755A5C
    typing_sound = begin_sound(menu_effect("gui/hud_typingtext.wav", 0.5f, true));
    return typing_sound != 0;
}

void stop_typing_sound() {
    note(0x1B237C, "");
    if (g_sounds) g_sounds->stop(typing_sound);
    typing_sound = 0;
}

void LoopedMenuSound::play(const char* file, float loudness) {
    if (sound_is_heard(m_sound)) {
        note(0x19BB6C, as_text(loudness));
        if (g_sounds) g_sounds->set_volume(m_sound, loudness);
        return;
    }
    note(0x16C948, std::string(file) + " " + as_text(loudness) + " over and over");
    m_sound = begin_sound(menu_effect(file, loudness, true));
}

void LoopedMenuSound::keep_pitch() { keep_sound_pitch(m_sound); }

void LoopedMenuSound::set_pitch(float pitch) {
    if (!sound_is_heard(m_sound)) return;
    note(0x19BC68, as_text(pitch));
    if (g_sounds) g_sounds->set_pitch(m_sound, pitch);
}

void LoopedMenuSound::play_at(const char* file, float pitch, float fade_in) {
    if (sound_is_heard(m_sound)) return set_pitch(pitch);
    note(0x16C948, std::string(file) + " 1 over and over at " + as_text(pitch));
    sound::Effect effect = menu_effect(file, 1, true);
    effect.pitch = pitch, effect.fade_in = fade_in;
    m_sound = begin_sound(effect);
}

void LoopedMenuSound::fade(float seconds) {
    if (!sound_is_heard(m_sound)) return;
    note(0x1E490C, as_text(seconds));
    if (g_sounds) g_sounds->fade_out(m_sound, seconds);   // and is still this one until it is over
    else m_sound = 0;
}

void LoopedMenuSound::stop() {
    if (!sound_is_heard(m_sound)) return;
    note(0x1B237C, "");
    if (g_sounds) g_sounds->stop(m_sound);
    m_sound = 0;
}

constexpr uint32_t kTuneWay = sound::kClearsWaiting | 8;   // the 8 counts for nothing

static void quiet_surroundings(bool on, float seconds) {
    if (g_sounds) {
        if (on) g_sounds->streams().fade_groups(1u << sound::kSurroundings, seconds, 0);
        g_sounds->silence_groups(1u << sound::kEffects, on);   // the scene behind the menu
        if (!on) g_sounds->streams().hold_group(sound::kSurroundings, false);
    }
    if (!on) begin_surrounding_sound_again();        // that of the level before, if there was one
}

void quiet_menu_surroundings(bool on) {
    note(on ? 0x1CFFCC : 0x4D97A4, on ? "5 0.3 0" : "");
    quiet_surroundings(on, 0.3f);
}

void choose_menu_music(bool on, bool at_title, bool with_tune) {
    note(0x4C1570, std::to_string(on) + " " + std::to_string(at_title) + " " + std::to_string(with_tune));
    quiet_surroundings(on, at_title ? 0 : 0.3f);
    if (with_tune) play_music(on ? "m_title99" : "m_select99", sound::kScript, kTuneWay);
}

void play_menu_tune(const char* name) {
    note(0x1B5CB0, std::string(name) + " 8 12 -1 -1");
    play_music(name, sound::kScript, kTuneWay);
}

void play_last_image_tune() {
    note(0x1B5CB0, "m_gallery_last 8 12 1 1");
    play_music("m_gallery_last", sound::kScript, kTuneWay, 1, 1, 2);
}

void play_gallery_track(const char* name, float seconds) {
    note(0x1B5CB0, std::string(name) + " 8 0 " + as_text(seconds) + " " + as_text(seconds));
    play_music(name, sound::kScript, 0, seconds, seconds);
}

void end_gallery_track(float seconds) {
    note(0x172CA4, as_text(seconds) + " 2");
    stop_music(sound::kAllMusic, sound::kThenNext, seconds);
}

void end_menu_music(float seconds) {
    note(0x172CA4, as_text(seconds) + " 12");
    stop_music(sound::kAllMusic, sound::kStopClears | sound::kNorWaiting, seconds);
}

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
