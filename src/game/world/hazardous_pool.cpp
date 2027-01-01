#include "game/world/hazardous_pool.h"

#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/graphics/held_model.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/entity.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CHazarousPoolComponent::s_class = a_class<CHazarousPoolComponent, CComponent>("CHazarousPoolComponent");

namespace {

constexpr float kFrames = 30.0f;                     // @ 0x0074B860, in a second

HeldModel* model_of(const CEntity& pool) {
    auto* const part = static_cast<CModelUpdaterComponent*>(pool.way(Way::kModelUpdater));
    return part ? part->m_held : nullptr;            // FIX (A): without either the original goes on through null
}

}  // namespace

void CHazarousPoolComponent::declare(Declare<CHazarousPoolComponent>& d) {
    using C = CHazarousPoolComponent;
    d.field<&C::m_speed>("m_fSpeed", 0.0f);
    d.field<&C::m_most_speed>("m_fMaxSpeed", 200.0f);
    d.field<&C::m_fill_speed>("m_fFillSpeed", 10.0f);
    d.field<&C::m_acceleration>("m_fAcceleration", 10.0f);
    d.field<&C::m_lasts>("m_fTotalTime", 4.0f);
    d.field<&C::m_drain_sound>("m_sDrainSound", "generic/drenaje_adn.wav");
    d.field<&C::m_fanfare>("m_sFanfareSound", "streams/music/event_jingle_placeholder.wav");
    d.told<&C::activate>("Activate", "b");
}

void CHazarousPoolComponent::pre_begin_play() { m_kept_as = StringId((std::string("entity_") + entity->name.c_str() + "_enabled").c_str()); }

void CHazarousPoolComponent::begin_play() { player_is_reset(g_game->m_board); }

void CHazarousPoolComponent::player_is_reset(Blackboard& kept) {
    bool is_there = false;
    if (kept.get(section_of_level(), m_kept_as, &is_there)) set_there(is_there, false);
    else tell_level();
}

void CHazarousPoolComponent::keep(bool there) const { g_game->m_board.set(section_of_level(), m_kept_as, there); }

void CHazarousPoolComponent::tell_level() const { script::call("Scenario.EnableHazarous", {entity->name.c_str(), m_is_there}); }

void CHazarousPoolComponent::set_there(bool there, bool keeps) {
    m_is_there = there;
    entity->turn(there);
    if (keeps) keep(there);
    tell_level();
}

void CHazarousPoolComponent::activate(MemoryStream& given) {
    bool there = true;
    given.move_to(0);
    given.read(&there, 1);
    set_there(there, true);
}

// It is kept as gone from here on, though it hurts until it is.
void CHazarousPoolComponent::drain() {
    if (m_drains || m_is_drained) return;
    m_drains = true;
    m_seconds_left = m_lasts;
    m_speed = 0;
    keep(false);
    if (g_minimap) g_minimap->pool_begins_to_drain(m_kept_as);
    lock_panels({.upper = true, .map = true});
    begin_sound({.file = StringId(m_drain_sound.c_str())});
}

void CHazarousPoolComponent::fill() {
    if (m_fills) return;
    m_fills = true;
    m_seconds_left = m_lasts;
    set_there(true, true);
    m_full_at = entity->place.place();
    entity->put_at({m_full_at.x, canonical(m_full_at.y - canonical(kFrames * canonical(m_fill_speed * m_lasts))), m_full_at.z}, false);
}

void CHazarousPoolComponent::step(float delta) {
    CComponent::step(delta);
    if (m_drains && !m_is_drained) drains_on(delta);
    if (!m_fills) return;
    m_seconds_left = canonical(m_seconds_left - delta);
    Vector3 at = entity->place.place();
    at.y = canonical(at.y + canonical(m_fill_speed * canonical(delta * kFrames)));
    if (at.y > m_full_at.y) at.y = m_full_at.y;
    entity->place.put_at(at);
    entity->was_placed = true;
    if (m_seconds_left < 0) m_fills = false, m_seconds_left = 0;
}

void CHazarousPoolComponent::drains_on(float delta) {
    m_seconds_left = canonical(m_seconds_left - delta);
    if (m_speed < m_most_speed) m_speed = canonical(m_speed + canonical(m_acceleration * delta));
    Vector3 at = entity->place.place();
    at.y = canonical(at.y - canonical(m_speed * canonical(delta * kFrames)));
    entity->place.put_at(at);
    entity->was_placed = true;
    if (m_seconds_left < 0) is_empty();
    else if (g_minimap) g_minimap->pool_drains(m_seconds_left, m_lasts);
}

void CHazarousPoolComponent::is_empty() {
    static const StringId kGame("GAME"), kSeal("CurrentDNAMechID"), kSealLevel("CurrentDNAMechScenario"), kSealWants("CurrentDNAMechMax");
    m_is_drained = true, m_drains = false, m_seconds_left = 0;
    if (g_minimap) g_minimap->pool_is_drained();
    script::call("CurrentScenario.OnHazarousPoolDrain", {entity->name.c_str()});
    set_there(false, true);
    g_game->m_board.set(kGame.hash(), kSeal, String(""));
    g_game->m_board.set(kGame.hash(), kSealLevel, String(""));
    g_game->m_board.set(kGame.hash(), kSealWants, int32_t{0});
    tell_of_seal(true);
    g_game->keep(String("AfterDNAHazardousPoolDrained"), String(""), {});
}

void CHazarousPoolComponent::turned_on() {
    if (HeldModel* const model = model_of(*entity)) model->set_shown(true), model->set_on(true);
}

void CHazarousPoolComponent::turned_off() {
    if (HeldModel* const model = model_of(*entity)) model->set_shown(false), model->set_on(false);
}

}  // namespace msr::game
