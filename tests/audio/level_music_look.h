// The calls of tests/audio/level_music.py, for music_probe.cpp with the whole game behind it.
#pragma once
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/base/named_values.h"
#include "game/data/file_reader.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/callbacks_component.h"
#include "game/world/entity.h"
#include "game/world/level_music.h"
#include "game/world/surrounding_sounds.h"
#include "player_look.h"

namespace {

msr::game::IngameMode* play;
Fight* the_fight;

void begin_with(SoundPlayer& player, MusicKeeper& keeper, Fight& fight) {
    static msr::game::GameObject game;
    msr::game::g_game = &game;
    msr::game::g_sounds = &player;
    msr::game::g_music = &keeper;
    play = new msr::game::IngameMode;
    play->m_name = String("INGAME");
    the_fight = &fight;
    msr::game::GameObject::s_modes.push_back(play);
}

void show_how(const msr::game::HowHeard& of) { say(of.m_fade_in, of.m_fade_out, of.m_wait, of.m_volume), std::printf(" %d", of.m_reverb); }

void show_surroundings() {
    const auto named = [](const StringId& name) { return *name.c_str() ? name.c_str() : "-"; };
    for (const auto& each : msr::game::g_surrounding_sounds.all) {
        std::printf("surroundings %s %s", named(each.m_name), named(each.m_file)), show_how(each.m_how);
        for (const auto& [name, how] : each.m_after) std::printf(" after %s", named(name)), show_how(how);
        std::printf("\n");
    }
}

bool call_of_level(const std::string& what) {
    using namespace msr::game;
    const auto name = [] { return StringId(word().c_str()); };
    g_game->m17F8 = the_fight->boss;
    play->m_end = the_fight->is_her_end;
    if (what == "level") {
        const auto file = bytes();
        forget_level_music();
        read_level_music(file);
    } else if (what == "area") {
        const StringId area = name(), setup = name();
        choose_level_music(area, setup, number() != 0);
    } else if (what == "hold") {
        hold_level_music(number() != 0);
    } else if (what == "scenery") {
        drop_hold_of_surrounding_sounds(), drop_hold_of_level_music();   // as turn_scenery_on of level_loading_steps.cpp has it
    } else if (what == "again") {
        if (!begin_level_music_again()) stop_music(kAllMusic & ~(1u << kLoading), kNorWaiting, 0);   // as sound_there.cpp has it
    } else if (what == "dark") {
        const StringId area = name();
        end_music_before(area, name());
    } else if (what == "surroundings") {
        const auto file = bytes();
        forget_surrounding_sounds();
        read_surrounding_sounds(file);
        show_surroundings();
    } else if (what == "sound") {
        const StringId its = name();
        choose_surrounding_sound(its, number() != 0);
    } else if (what == "hold_sound") {
        hold_surrounding_sounds(number() != 0);
    } else if (what == "sound_again") {
        begin_surrounding_sound_again();
    } else if (what == "end_sound") {
        end_surrounding_sound(number() != 0);
    } else if (what == "sounds_on") {
        turn_surrounding_sounds(number() != 0);
    } else if (what == "happens") {
        const auto kind = int16_t(std::stoi(word()));
        const auto given = bytes();
        data::FileReader from(given);
        NamedValues values;
        values.read(from, false);
        static CEntity nobody;
        static CCallbacksComponent callbacks;
        static CAnimatedNode node;
        callbacks.entity = &nobody;
        callbacks.happened(kind, &values, node);
    } else if (what == "kind") {
        set_fought_kind(name());
        the_fight->boss = g_game->m17F8;
    } else {
        return false;
    }
    return true;
}

void show_level() {
    const auto named = [](const char* name) { return *name ? name : "-"; };
    const auto entry = [&](const msr::game::MusicOfArea* of) {
        if (of) std::printf(" %s %s %s", of->m_area.c_str(), of->m_setup.c_str(), named(of->m_music.c_str()));
        else std::printf(" none");
    };
    const auto& of = msr::game::g_level_music;
    std::printf("level"), entry(of.now);
    std::printf(" held %d", of.is_held), entry(of.waits);
    std::printf(" fights %s\n", named(the_fight->boss.c_str()));
    const auto& sounds = msr::game::g_surrounding_sounds;
    const auto sound = [&](const msr::game::SurroundingSound* its) { return its ? its->m_name.c_str() : "none"; };
    std::printf("sound %s on %d held %d %s\n", sound(sounds.now), sounds.is_on, sounds.is_held, sound(sounds.waits));
}

}  // namespace
