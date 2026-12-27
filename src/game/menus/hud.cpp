#include "game/menus/hud.h"

#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/widget_call.h"
#include "game/reflection/declare.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/life_component.h"

namespace msr::game {

constinit CClass CHUD::s_class = a_class<CHUD, CDisplayObjectContainer>("CHUD");

namespace {

const CLifeComponent* life_of_player() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    return player ? life_of(*player) : nullptr;
}

}  // namespace

// Left out: the flash for steady harm (0x004F952C), and that it hears of the weapons, the abilities and Aeion (five more listeners).
void CHUD::on_start() {
    CDisplayObjectContainer::on_start();
    m_locked = false;
    mF0 = true;
    m_hears_items = {this, [](void* who, const ItemChange& change) { return static_cast<CHUD*>(who)->hear_of_item(change), true; }};
    m_hears_life = {this, [](void* who) { return static_cast<CHUD*>(who)->show_energy(false), true; }};   // @ 0x004F88BC
    if (!g_game) return;                                 // FIX (A): there is no game in some tests
    g_game->m_item_listeners.add(m_hears_items);
    g_game->m_life_listeners.add(m_hears_life);
}

CHUD::~CHUD() {
    if (!g_game) return;
    g_game->m_item_listeners.remove(m_hears_items);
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
        case "OnPlayerDead"_name: break;
        default: log_once("Scripts call functions of the HUD that do nothing yet");
    }
    return NoAnswer{};
}

}  // namespace msr::game
