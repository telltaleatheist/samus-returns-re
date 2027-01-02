#include "game/world/level_music.h"

#include <cstring>

#include "game/data/file_reader.h"
#include "game/engine/game_modes.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/sound/game_music.h"
#include "game/world/actor_class.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"
#include "game/world/spawn_point.h"

namespace msr::game {

LevelMusic g_level_music;

namespace {

const StringId& standard() {                         // at 0x0070816C: a kind, and an area without its own
    static const StringId kStandard("default");
    return kStandard;
}
const StringId& standard_setup() {                   // at 0x00708168
    static const StringId kStandard("Default");
    return kStandard;
}

template <class T> const T* named(const List<T>& all, StringId T::*name, const StringId& wanted, const StringId& otherwise) {
    for (const StringId& which : {wanted, otherwise})
        for (const T& each : all)
            if (each.*name == which) return &each;
    return nullptr;
}

// Left out: another kind than the standard one, which nothing asks for (+0x4D8 of the player of music). 0x001A9818
const MusicOfArea* music_of(const StringId& area, const StringId& setup) {
    const MusicOfKind* const kind = named(g_level_music.all, &MusicOfKind::m_kind, standard(), standard());
    const MusicOfSetup* const its = kind ? named(kind->m_setups, &MusicOfSetup::m_setup, setup, standard_setup()) : nullptr;
    return its ? named(its->m_areas, &MusicOfArea::m_area, area, standard()) : nullptr;
}

bool her_end_goes_on() {
    const auto* const play = g_game ? static_cast<const IngameMode*>(g_game->find_mode(String("INGAME"))) : nullptr;
    return play && play->m_end;
}

// @ 0x00186A88
void begin(const MusicOfArea& its) {
    if (her_end_goes_on()) return;
    if (*its.m_music.c_str()) play_music(its.m_music.c_str(), sound::kEnvironment, 0);
    else stop_music(1u << sound::kEnvironment, sound::kThenNext);
    g_level_music.now = &its;
}

}  // namespace

void forget_level_music() { g_level_music = LevelMusic(); }

bool read_level_music(data::Bytes file) {
    List<MusicOfKind>& all = g_level_music.all;
    data::FileReader from(file, 8);                  // "MSEM" and a version, which it doesn't look at
    // FIX (A): the original makes room for any number, and reads on behind the file's end.
    const auto grow = [](auto& list) -> auto& {
        list.resize(list.size() + 1);
        return list[list.size() - 1];
    };
    const auto kinds = from.take<int32_t>();
    for (int32_t i = 0; i < kinds && from.good(); ++i) {
        MusicOfKind& kind = grow(all);
        kind.m_kind = StringId(from.text());
        const auto setups = from.take<int32_t>();
        for (int32_t k = 0; k < setups && from.good(); ++k) {
            MusicOfSetup& setup = grow(kind.m_setups);
            setup.m_setup = StringId(from.text());
            const auto areas = from.take<int32_t>();
            for (int32_t n = 0; n < areas && from.good(); ++n) {
                MusicOfArea& area = grow(setup.m_areas);
                area.m_area = StringId(from.text());
                area.m_setup = setup.m_setup;
                area.m_music = String(from.text());
                from.skip(12);
                const auto others = from.take<int32_t>();
                for (int32_t m = 0; m < others && from.good(); ++m) from.text(), from.skip(12);
            }
        }
    }
    if (!from.good()) all.clear();
    return from.good();
}

void choose_level_music(const StringId& area, const StringId& setup, bool again) {
    LevelMusic& of = g_level_music;
    if (of.now && of.now->m_area == area && of.now->m_setup == setup && !again) return;
    const MusicOfArea* const its = music_of(area, setup);
    if (!its) return;
    if (of.is_held) of.waits = its;
    else begin(*its);
}

bool begin_level_music_again() {
    if (!g_level_music.now) return false;
    begin(*g_level_music.now);
    return true;
}

void hold_level_music(bool held) {
    LevelMusic& of = g_level_music;
    if (of.is_held != held) {
        if (of.is_held && of.waits) begin(*of.waits);
        of.waits = nullptr;
    }
    of.is_held = held;
}

void drop_hold_of_level_music() { g_level_music.is_held = false, g_level_music.waits = nullptr; }

void end_music_before(const StringId& area, const StringId& setup) {
    if (g_level_music.is_held) return;
    const MusicOfArea* const its = music_of(area, setup);
    if (g_music && !g_music->plays(StringId(its ? its->m_music.c_str() : ""), 1u << sound::kEnvironment)) stop_music(1u << sound::kEnvironment, sound::kNorWaiting);
}

void fights_boss(const CEntity& boss) {
    if (!g_game) return;
    if (boss.actor_class) set_fought_kind(boss.actor_class->name);
    if (!boss.way(Way::kLife)) return;
    if (const CSpawnPointComponent* const point = point_of(boss)) g_game->m17F4 = StringId(point->group());
}

void fights_nobody() {
    if (!g_game) return;
    set_fought_kind(StringId());
    g_game->m17F4 = StringId();
}

void set_fought_kind(const StringId& kind) {
    for (const char* const each : {"gamma", "zeta", "omega"})
        if (std::strstr(kind.c_str(), each)) {
            g_game->m17F8 = StringId(each);
            return;
        }
    g_game->m17F8 = kind;
}

sound::Fight fight_now() {
    if (!g_game) return {};
    const auto* const level = static_cast<const Scenario*>(game_entities().m_scenario);
    return {g_game->m17F8, g_game->m17F4, level ? level->m_name : StringId(), her_end_goes_on()};
}

}  // namespace msr::game
