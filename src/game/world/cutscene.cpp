#include "game/world/cutscene.h"

#include <cstring>
#include <string>
#include <utility>

#include "game/combat/shots.h"
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/world/aim_component.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"

namespace msr::game {

Cutscenes g_cutscenes;

namespace {

void call(const String& script) {
    if (*script.c_str()) script::call(script.c_str());
}

// Unlike what else is set in a blackboard, a lock doesn't keep this out. @ 0x006A4F40
void mark(Section& section, const StringId& name) {
    bool was = false;
    if (section.values.get(name.hash(), &was) && was) return;
    section.values.set(name, true);
    section.set_changed();
}

// What an actor of a take calls by its animation, where the player couldn't go on without it: a thing is found, which nothing else finds then.
struct ActorCall { const char *take, *function, *thing; };
constexpr ActorCall kActorCalls[] = {
    {"cutscenes/introteleporterarea01/takes/01/introteleporterarea0101.bmscu", "Usable.Discover", "LE_Teleporter_01_01"},
    {"cutscenes/introdnastatue/takes/01/introdnastatue01.bmscu", "Usable.Discover", "LE_ChozoUnlockAreaDNA"},
};

void call_as_actors(const String& take) {
    for (const ActorCall& each : kActorCalls)
        if (take == each.take) script::call(each.function, {each.thing});
}

CInputComponent* input_of_player() {
    const CEntity* const player = game_entities().m_player.get();
    return player ? static_cast<CInputComponent*>(player->way(Way::kInput)) : nullptr;
}

}  // namespace

bool Take::read(data::Bytes file) {
    if (file.size() < 8 || std::memcmp(file.data(), "MSCU", 4) != 0) return false;
    data::FileReader from(file, 8);
    Take its;
    its.m_name = m_name;
    from.text();                                     // +0x30, its category
    its.m_next.set(from.text());
    from.text(), from.text();                        // +0x7C, +0x90
    for (String* const each : {&its.m_start_script, &its.m_end_script, &its.m_skip_script, &its.m_last_script}) each->set(from.text());
    from.flag();                                     // +0x108
    its.m_can_be_skipped = from.flag();
    if (!from.good()) return false;
    *this = its;
    return true;
}

bool Cutscenes::launch(const String& name) {
    CEntity* const player = game_entities().m_player.get();
    if (const auto* const life = player ? static_cast<const CLifeComponent*>(player->way(Way::kLife)) : nullptr; life && !(life->m_life > 0)) return false;
    Take take;
    take.m_name = name;
    m_plays = m_read && m_read(name, take);
    if (!m_plays) return true;
    m_take = take;
    call(take.m_start_script);
    if (!std::exchange(m_player_told, true) && player) {
        // Left out: of the parts with input of their own, those for her abilities (0x003054FC) and her guns (0x002AA260, 0x0034C198), and what 0x002C753C does to her movement.
        if (CInputComponent* const its = input_of_player()) its->hear_nothing();
        if (auto* const its = static_cast<CAimComponent*>(player->way(Way::kAim))) its->forget();
    }
    script::call("guicallbacks.OnCutsceneStarted", {name.c_str(), false});
    return true;
}

void Cutscenes::finish() {
    m_player_told = false;
    if (CInputComponent* const its = input_of_player()) its->hear_again();   // left out: her abilities (0x00305BB0)
    script::call("guicallbacks.OnCutsceneFinished", {false});
    m_plays = false;
}

// FIX (A): the original plays it, and does this when the player skips it, from the fade out to the fade in. docs/cutscenes.md has what stays different.
void Cutscenes::pass_over() {
    static const StringId kPlayed("PlayedCutscenes");
    if (!m_plays) return;
    while (m_plays) {
        const Take take = m_take;
        m_is_skipping = take.m_can_be_skipped;
        log_once("A cutscene is passed over, as nothing plays it yet: " + std::string(take.m_name.c_str()));
        if (take.m_can_be_skipped) call(take.m_skip_script);
        call_as_actors(take.m_name);
        for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board}) mark(board->section(kPlayed.hash()), StringId(take.m_name.c_str()));
        m_plays = false;
        call(take.m_end_script);
        if (*take.m_next.c_str() && launch(take.m_next) && m_plays) continue;
        finish();
        call(take.m_last_script);
    }
    const bool was_skipping = std::exchange(m_is_skipping, false);
    ScreenFade& fade = g_game->m_first_fade;
    // A fade in that waits would have come while the original plays one that can't be skipped: a message right after would keep it waiting, and be in the dark.
    if (!fade.m_fade_in_waits && !(was_skipping && fade.m_is_out)) return;
    constexpr float kBlack[3] = {};
    fade.drop_fade_in();
    fade.fade_in(0, 0.5f, 0.25f, kBlack);
}

}  // namespace msr::game
