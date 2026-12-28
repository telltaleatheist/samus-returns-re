// The calls of tests/audio/level_music.py, for music_probe.cpp with the whole game behind it.
#pragma once
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/sound/game_music.h"
#include "game/world/level_music.h"
#include "player_look.h"

namespace {

msr::game::IngameMode* play;
Fight* the_fight;

void begin_with(MusicKeeper& keeper, Fight& fight) {
    static msr::game::GameObject game;
    msr::game::g_game = &game;
    msr::game::g_music = &keeper;
    play = new msr::game::IngameMode;
    play->m_name = String("INGAME");
    the_fight = &fight;
    msr::game::GameObject::s_modes.push_back(play);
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
    } else if (what == "again") {
        if (!begin_level_music_again()) stop_music(kAllMusic & ~(1u << kLoading), kNorWaiting, 0);   // as sound_there.cpp has it
    } else if (what == "dark") {
        const StringId area = name();
        end_music_before(area, name());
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
}

}  // namespace
