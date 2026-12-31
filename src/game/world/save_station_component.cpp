#include "game/world/save_station_component.h"

#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/tank_signs.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/audio_component.h"
#include "game/world/fx_component.h"
#include "game/world/script_component.h"
#include "game/world/sound_there.h"

namespace msr::game {

constinit CClass CCharClassSaveStationUsableComponent::s_class = a_class<CCharClassSaveStationUsableComponent, CCharClassUsableComponent>("CCharClassSaveStationUsableComponent");
constinit CClass CSaveStationUsableComponent::s_class = a_class<CSaveStationUsableComponent, CUsableComponent>("CSaveStationUsableComponent");

void CCharClassSaveStationUsableComponent::declare(Declare<CCharClassSaveStationUsableComponent>& d) {
    d.field<&CCharClassSaveStationUsableComponent::m_save_effect>("m_sSaveFXID", "");
}

// 0x001E472C with 1, 0, 0: the sign is known.
bool CSaveStationUsableComponent::can_be_used() const {
    g_game->m_board.set(StringId("Legend").hash(), StringId("savestation"), int32_t{2});
    return true;
}

// FIX (A): without such settings the original reads past their end, and without a part for effects through null.
void CSaveStationUsableComponent::show_saving(bool on) {
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (effects && settings && is_a(*settings, &CCharClassSaveStationUsableComponent::s_class)) effects->enable(static_cast<const CCharClassSaveStationUsableComponent*>(settings)->m_save_effect, on, on);
}

// FIX (A): with a name without "_" the original looks before its text.
String CSaveStationUsableComponent::start_point() const {
    const char* const name = entity->name.c_str();
    const char* const from = std::strchr(name, '_');
    return String((std::string("ST") + (from ? from : name)).c_str());
}

// FIX (A): where the save fails, the use ends; the original's goes on for good. And the station may be gone by the time it is told.
void CSaveStationUsableComponent::use_begins() {
    const auto finished = [station = EntityHandle(entity)](bool good) {  // @ 0x00405740
        CEntity* const its = station.get();
        auto* const part = its ? dynamic_cast<CSaveStationUsableComponent*>(its->part(StringId("USABLE"))) : nullptr;
        if (!part) return;
        if (good) part->m_has_saved = true;
        else if (part->state() == kIsUsed) part->end_use(false);
    };
    const bool is_asked = g_game->save(String(entity->name.c_str()), start_point(), true, finished);
    m_has_saved = false;
    show_saving(true);
    static const StringId kSaves("props/savestation/savestation_loop.wav");
    if (!sound_is_heard(m_sound)) m_sound = sound_of(*entity, kSaves, {.volume = 0.6f, .near = 500, .far = 5000, .pitch = 1, .fade_in = 0.25f, .loops = true});
    if (!is_asked) end_use(false);
}

void CSaveStationUsableComponent::use_steps(float) {
    if (m_has_saved) end_use(true);
}

void CSaveStationUsableComponent::use_ends() {
    end_sound(*entity, m_sound, 0.25f);
    show_saving(false);
}

void CSaveStationUsableComponent::end_use(bool says_so) {
    play_with_hud_again(g_game->m_menu_of_play);
    lock_panels();
    CUsableComponent::end_use(says_so);
}

bool CSaveStationUsableComponent::leave(CEntity* player, const String& to) {
    if (!player) return false;
    const CEntity* const of = m_belongs_to.get();
    if (auto* const effects = of ? dynamic_cast<CFXComponent*>(of->way(Way::kFX)) : nullptr) effects->enable_all(false, false);
    m_player = EntityHandle(player);
    if (CScriptComponent* const script = script_of(*entity)) script->call_own("OnLevelChangeUse", {to.c_str(), player->name.c_str()});
    start_actions(kLeaves);
    ask(kLeaves);
    m_leaves_for = 0;
    return true;
}

void CSaveStationUsableComponent::leave_steps(float delta) {
    m_leaves_for = crt::canonical(m_leaves_for + delta);
    if (waits_for_arrival_music(m_leaves_for)) return;
    end_music_stream();
    const CEntity* const player = m_player.get();
    if (CScriptComponent* const script = script_of(*entity); script) script->call_own("OnLevelChangeUseEnd", {player ? player->name.c_str() : ""});
    end_use(false);
}

void CSaveStationUsableComponent::end_ends() {
    CUsableComponent::end_ends();
    begin_to_fill();
}

}  // namespace msr::game
