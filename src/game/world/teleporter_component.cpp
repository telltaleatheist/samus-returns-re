#include "game/menus/ingame_menu.h"
#include "game/world/teleporter_component.h"

#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/sound/game_music.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/script_component.h"
#include "game/world/smart_object.h"

namespace msr::game {

constinit CClass CTeleporterUsableComponent::s_class = a_class<CTeleporterUsableComponent, CUsableComponent>("CTeleporterUsableComponent");

EntityHandle g_station_that_asks;

void CTeleporterUsableComponent::declare(Declare<CTeleporterUsableComponent>& d) {
    using C = CTeleporterUsableComponent;
    d.told<&C::accepted_station>("OnTeleportAccept", "s");     // it reads two texts, and is registered with one
    d.told<&C::no_station>("OnTeleportCancel", "");
    d.told<&C::switch_on_by_name>("DiscoverFX", "");
}

StringId teleport_locations() {
    static const StringId kName("teleport_locations");
    return kName;
}

namespace {

constexpr float kOff[4] = {1, 1, 1, 0}, kOn[4] = {0.3f, 0.3f, 0, 1}, kFlash[4] = {1, 1, 0, 1};   // @ 0x00792C98, 0x00792CA8, 0x00792CB8

const StringId& flow() { static const StringId kName("MP_FlowAdditiveAlphaClipMtl00_00"); return kName; }   // @ 0x00708930
const StringId& glow() { static const StringId kName("MP_FXMeshMtl00_00"); return kName; }                 // @ 0x007514E8

// Where the ride goes, "level|station": one for all stations. @ 0x00792CE8
String& destination() { static String its(""); return its; }

DrawnModel* drawn_of(const CEntity& entity) {
    CComponent* const part = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = part ? part->drawn_model() : nullptr;
    return drawn && drawn->model() ? drawn : nullptr;
}

// The second material's color as it is, but with that alpha.
bool glow_with(const DrawnModel& drawn, float alpha, float (&color)[4]) {
    for (float& each : color) each = 1;
    if (!drawn.mix_color(glow(), 0, color)) return false;
    color[3] = alpha;
    return true;
}

// FIX (A), here and below: without a drawn model the original reads through null in all but player_is_reset.
void show_as(const CEntity& entity, const float (&color)[4], float alpha, bool glow_first) {
    DrawnModel* const drawn = drawn_of(entity);
    if (!drawn) return;
    if (!glow_first) drawn->set_mix_color(flow(), 0, color);
    if (float its[4]; glow_with(*drawn, alpha, its)) drawn->set_mix_color(glow(), 0, its);
    if (glow_first) drawn->set_mix_color(flow(), 0, color);
}

}  // namespace

void CTeleporterUsableComponent::begin_play() { player_is_reset(g_game->m_board); }

void CTeleporterUsableComponent::renew() {
    CUsableComponent::renew();
    m_brightens_for = 0;
    m_was_found = false;
}

// The look is that of before: a station that is found by what is kept has it from the second time on.
void CTeleporterUsableComponent::player_is_reset(Blackboard& kept) {
    const NamedValues& stations = kept.section(found_section()).values;
    const uint32_t own = found_name().hash();
    if (m_was_found && m_is_active) show_as(*entity, kOn, 1, false);
    m_was_found = false;
    int32_t count = 0;
    bool is_first = true;                            // the section's own id
    for (const NamedValues::Entry& each : stations.entries()) {
        if (std::exchange(is_first, false) || stations.find(each.id)->kind != 's') continue;
        ++count;
        if (each.id == own) m_was_found = true;
        if (count > 1 || each.id != own) m_knows_another = true;
    }
}

void CTeleporterUsableComponent::step(float delta) {
    CUsableComponent::step(delta);
    if (!(m_brightens_for > 0)) return;
    m_brightens_for = crt::canonical(m_brightens_for - delta);
    if (!(m_brightens_for <= 0)) return;
    if (DrawnModel* const drawn = drawn_of(*entity)) drawn->change_mix_color(flow(), 0, kOn, crt::canonical(m_seconds_to_brighten * 0.5f));
    m_brightens_for = -1;
}

void CTeleporterUsableComponent::find() {
    if (m_was_found || !m_is_active) return;
    m_was_found = true;
    if (const StringId name = found_name(); !name.empty() && g_game) g_game->m_board.set(found_section(), name, String(g_game->m_scenario.c_str()));
    ask(kIsFound);
}

void CTeleporterUsableComponent::was_turned_on() {
    if (m_was_found) show_as(*entity, kOn, 1, true);
}

void CTeleporterUsableComponent::was_turned_off() {
    if (m_was_found) show_as(*entity, kOff, 0, true);
}

void CTeleporterUsableComponent::found_begins() {
    CUsableComponent::found_begins();
    switch_on();
}

void CTeleporterUsableComponent::switch_on() {
    if (m_brightens_for != 0) return;
    m_brightens_for = m_seconds_to_brighten;
    if (DrawnModel* const drawn = drawn_of(*entity)) {
        drawn->change_mix_color(flow(), 0, kFlash, m_seconds_to_brighten);
        if (float its[4]; glow_with(*drawn, 1, its)) drawn->change_mix_color(glow(), 0, its, m_seconds_to_brighten);
    }
    static const StringId kOnSound("props/teleporter/teleporter_on.wav");
    sound_of(*entity, kOnSound, {.volume = 1, .near = 500, .far = 2000, .pitch = 1});
    if (g_minimap) g_minimap->station_has_changed(entity->name);
}

void CTeleporterUsableComponent::use_begins() {
    if (script_of(*entity)) g_station_that_asks = EntityHandle(entity);
}

void CTeleporterUsableComponent::accepted_station(MemoryStream& given) {
    char name[MemoryStream::kText + 1], level[MemoryStream::kText + 1];
    given.read_text(name);
    given.read_text(level);
    destination().set((std::string(level) + "|" + name).c_str());
}

void CTeleporterUsableComponent::ride_begins() {
    if (CScriptComponent* const script = script_of(*entity); script && *destination().c_str()) script->call_own("TeleportToDestination", {destination().c_str()});
    stop_music(sound::kAllMusic, sound::kThenNext, 0.3f);
    destination().set("");
}

void CTeleporterUsableComponent::go_on_using() {
    CUsableComponent::go_on_using();
    if (g_game) keep_level_blocks(g_game->m_board, section_of_level());   // 0x00270EA8
}

void CTeleporterUsableComponent::end_use(bool says_so) {
    if (g_game) play_with_hud_again(g_game->m_menu_of_play);
    lock_panels();
    CUsableComponent::end_use(says_so);
}

void CTeleporterUsableComponent::leave_ends() {
    if (g_game) g_game->keep(String(g_game->m_scenario.c_str()), String("[MANTAIN]"), {});
}

void approach_station(const char* name) {
    static const StringId kUsable("USABLE");
    const CEntity* const its = game_entities().find(StringId(name), EntityLists::kAsScripts);
    CComponent* const part = its ? its->part(kUsable) : nullptr;
    if (part && is_a(*part, &CTeleporterUsableComponent::s_class)) static_cast<CTeleporterUsableComponent*>(part)->find();
}

}  // namespace msr::game
