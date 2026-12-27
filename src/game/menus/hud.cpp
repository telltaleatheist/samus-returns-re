#include "game/menus/hud.h"

#include <algorithm>

#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/widget_call.h"
#include "game/reflection/declare.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"

namespace msr::game {

constinit CClass CHUD::s_class = a_class<CHUD, CDisplayObjectContainer>("CHUD");

namespace {

const CLifeComponent* life_of_player() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    return player ? life_of(*player) : nullptr;
}

}  // namespace

// Left out: the flash for steady harm (0x004F952C), and that it hears of the beams, the abilities and Aeion (four more listeners).
void CHUD::on_start() {
    CDisplayObjectContainer::on_start();
    m_locked = false;
    mF0 = true;
    m_hears_items = {this, [](void* who, const ItemChange& change) { return static_cast<CHUD*>(who)->hear_of_item(change), true; }};
    m_hears_second_gun = {this, [](void* who) { return static_cast<CHUD*>(who)->show_ammo(), true; }};   // @ 0x004F9A54
    m_hears_life = {this, [](void* who) { return static_cast<CHUD*>(who)->show_energy(false), true; }};   // @ 0x004F88BC
    if (!g_game) return;                                 // FIX (A): there is no game in some tests
    g_game->m_item_listeners.add(m_hears_items);
    g_game->m_second_gun_listeners.add(m_hears_second_gun);
    g_game->m_life_listeners.add(m_hears_life);
}

CHUD::~CHUD() {
    if (!g_game) return;
    g_game->m_item_listeners.remove(m_hears_items);
    g_game->m_second_gun_listeners.remove(m_hears_second_gun);
    g_game->m_life_listeners.remove(m_hears_life);
}

// Left out: the Metroid DNA (0x004F7B4C) and the beams and missiles (0x0048AE28).
void CHUD::hear_of_item(const ItemChange& change) {
    if (change.item == "ITEM_MAX_LIFE"_name) show_energy(false);
}

void CHUD::show_energy(bool always) {
    if (const CLifeComponent* const life = life_of_player()) show_energy(life->m_life, life->m_most, always);
}

void CHUD::show_energy(float energy, float most, bool always) {
    constexpr float kNear = 0x1.4f8b58p-17f;             // 1e-5
    if (!always && !(m_energy - kNear > energy) && m_energy + kNear >= energy) return;
    m_energy = energy;
    if (m_menu) m_menu->set_energy(energy, most);         // FIX (A): the original reads through null
}

// Left out: the tanks, which only the menu sets, and the cross of the abilities (0x004FA808).
void CHUD::on_entered(const WidgetEvent& event) {
    CDisplayObjectContainer::on_entered(event);
    if (event.m_widget.get() != this) return;
    const auto* const status = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(this, "UpperComposition"), "StatusComposition");
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) {
        keep_part(m_ammo[kind].m_icon, status, kAmmo[kind].m_icon);
        keep_part(m_ammo[kind].m_counter, status, kAmmo[kind].m_counter);
        keep_part(m_ammo[kind].m_selection, status, kAmmo[kind].m_selection);
    }
}

// The kind that a shot would use up now stands out.
void CHUD::show_ammo() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    if (!player || !std::ranges::all_of(m_ammo, [](const Ammo& each) { return each.m_icon.get() && each.m_counter.get(); })) return;
    const auto* const items = static_cast<const CInventoryComponent*>(player->way(Way::kInventory));
    const auto* const guns = static_cast<const CGunComponent*>(player->way(Way::kGun));
    if (!items || !guns) return;
    const CGun* const gun = guns->in_use();
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) {
        const Ammo& its = m_ammo[kind];
        const float most = items->amount(StringId(kAmmo[kind].m_most));
        for (CDisplayObject* const each : {static_cast<CDisplayObject*>(its.m_icon.get()), static_cast<CDisplayObject*>(its.m_counter.get()), its.m_selection.get()})
            if (each) each->set_enabled(most > 0);
        if (!(most > 0)) continue;
        if (m_menu) m_menu->set_ammo(kind, items->amount(StringId(kAmmo[kind].m_has)), most);   // FIX (A): the original reads through null
        const bool chosen = gun && gun->m_name == StringId(kAmmo[kind].m_gun);
        set_alpha(its.m_icon.get(), chosen ? 1.0f : 0.6f);
        set_alpha(its.m_selection.get(), chosen ? 0x1.54fdf4p-1f : 0.0f);
        set_alpha(its.m_counter.get(), chosen ? 1.0f : 0.6f);
    }
}

CallAnswer CHUD::call(uint32_t name, const CallArguments* arguments) {
    const char* letters;
    switch (name) {
        case "UnlockEnabled"_name: case "UpdateAbilitySelector"_name: case "UpdateDNACounter"_name: case "UpdateSecondaryGunsInfo"_name:
        case "UpdateWeaponsSelector"_name: case "OnPlayerDead"_name: case "OnPlayerRevived"_name: case "UpdatePlayerMaxEnergy"_name:
        case "OnContinuousDamageStart"_name: case "OnContinuousDamageEnd"_name: case "ResetContinuousDamage"_name: letters = ""; break;
        case "LockEnabled"_name: case "UpdatePlayerEnergy"_name: case "UpdatePlayerSpecialEnergy"_name: letters = "b"; break;
        case "StartImpactDamageAnimation"_name: letters = "f"; break;
        default: return CDisplayObjectContainer::call(name, arguments);
    }
    if (!arguments) return WhatIsOnTop{};
    if (!arguments->are(letters)) return CDisplayObjectContainer::call(name, arguments);
    switch (name) {
        case "LockEnabled"_name: set_enabled(arguments->yes(0)), m_locked = true; break;
        case "UnlockEnabled"_name: m_locked = false; break;
        case "OnPlayerRevived"_name: show_energy(false), show_energy(true); break;
        case "UpdatePlayerMaxEnergy"_name: show_energy(false); break;
        case "UpdatePlayerEnergy"_name:
            show_energy(false);
            if (arguments->yes(0)) show_energy(true);
            break;
        case "UpdateSecondaryGunsInfo"_name: show_ammo(); break;
        case "OnPlayerDead"_name: break;
        default: log_once("Scripts call functions of the HUD that do nothing yet");
    }
    return NoAnswer{};
}

}  // namespace msr::game
