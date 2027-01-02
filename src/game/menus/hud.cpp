#include "game/menus/hud.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "game/engine/game_steps.h"
#include "game/math/ease.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/panels_lock.h"
#include "game/menus/placement.h"
#include "game/menus/widget_call.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

CHUD* hud_in_play() {
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu ? static_cast<CHUD*>(menu->m_composition.get()) : nullptr;
}

// The HUD doesn't step while the game waits, so it would hum on. @ 0x004FC730
void stop_cancel_hum() {
    if (CHUD* const hud = hud_in_play()) hud->m_cancel_hum.stop();
}

constinit CClass CHUD::s_class = a_class<CHUD, CDisplayObjectContainer>("CHUD");

namespace {

constexpr float kNear = 0x1.4f8b58p-17f;                 // 1e-5

CDisplayObject* harm_light(const CHUD* hud) {
    return part_of<CDisplayObject>(part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(hud, "UpperComposition"), "StatusComposition"), "UpperScreenHighlight");
}

const CLifeComponent* life_of_player() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    return player ? life_of(*player) : nullptr;
}

// What the cross has at the top, the left, the right and below, and how each icon looks: when she lacks it, when it can't be used now, and else. @ 0x00761818
struct AbilityLook {
    const char* m_name;
    Color m_colors[3];
};
constexpr AbilityLook kAbilityLooks[CHUD::kAbilities] = {
    {"ScanningPulse", {{0.066666f, 0.254901f, 0.341176f, 1}, {0.0274f, 0.8068f, 0.996f, 0.6f}, {0.0274f, 0.8068f, 0.996f, 1}}},
    {"EnergyShield", {{0.066666f, 0.254901f, 0.341176f, 1}, {0, 1, 0, 0.6f}, {0, 1, 0, 1}}},
    {"EnergyWave", {{0.066666f, 0.254901f, 0.341176f, 1}, {1, 0.75f, 0, 0.6f}, {1, 0.75f, 0, 1}}},
    {"PhaseDisplacement", {{0.066666f, 0.254901f, 0.341176f, 1}, {0.9882f, 0.3058f, 1, 0.6f}, {0.9882f, 0.3058f, 1, 1}}},
};
constexpr Color kHasNone{0.062f, 0.219f, 0.298f, 1}, kHasIt{0.298f, 0.407f, 0.529f, 1};
constexpr uint32_t kGlowFrames = 21, kBurstFrames = 15, kBurstPictures = 13;
constexpr float kGlowAlpha[kGlowFrames] = {0.1f, 0.1f, 0.15f, 0.15f, 0.15f, 0.25f, 0.25f, 0.3f, 0.35f, 0.4f, 0.4f, 0.4f, 0.4f, 0.5f, 0.45f, 0.4f, 0.3f, 0.25f, 0.2f, 0.15f, 0.15f};   // @ 0x006C8420
constexpr float kFxAlpha = 0.8f;
constexpr Color kTaken{0.6f, 0.254901f, 0.341176f, 1};        // @ 0x0079C66C
constexpr float kTakenRate = 2.4f;                           // there, and as long back, in a second

// Of one that is on. The burst's last frames have the same picture, and go out. @ 0x006C8474, 0x0079C600
void glow(const CHUD::AbilitySign& sign, const AbilityLook& look, const CAbility& its) {
    auto* const still = part_of<CDisplayObject>(sign.m_parts.get(), "FX_Static");
    auto* const moves = part_of<CSprite>(sign.m_parts.get(), "FX_Dynamic");
    Color color = look.m_colors[2];
    if (its.state() == CAbility::kCharging) {
        color.a = crt::canonical((its.m_wait > 0 ? 1.0f - crt::canonical(crt::canonical(its.m_wait - its.m_seconds) / its.m_wait) : 1.0f) * kFxAlpha);
        if (still) still->set_enabled(true), still->set_color(color);
        if (moves) moves->set_enabled(false);
        return;
    }
    const uint32_t frame = sign.m_frame;
    if (still) {
        still->set_enabled(frame < kGlowFrames);
        if (frame < kGlowFrames) color.a = kGlowAlpha[frame], still->set_color(color);
    }
    if (!moves) return;
    moves->set_enabled(frame < kBurstFrames);
    if (frame >= kBurstFrames) return;
    color.a = (frame == 13 ? 0.66f : frame == 14 ? 0.33f : 1.0f) * kFxAlpha;
    moves->set_color(color);
    const uint32_t picture = std::min(frame + 1, kBurstPictures);
    const char name[] = {'F', 'X', '_', static_cast<char>('0' + picture / 10), static_cast<char>('0' + picture % 10), 0};
    moves->set_picture(String(name));
}

const CAbilityComponent* abilities_of_player() {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    return player ? abilities_of(*player) : nullptr;
}

}  // namespace

void CHUD::on_start() {
    CDisplayObjectContainer::on_start();
    m_locked = false;
    mF0 = true;
    change_harm(Harm::kNone);                            // in 0x004F952C
    m_hears_items = {this, [](void* who, const ItemChange& change) { return static_cast<CHUD*>(who)->hear_of_item(change), true; }};
    m_hears_second_gun = {this, [](void* who) { return static_cast<CHUD*>(who)->show_ammo(), true; }};   // @ 0x004F9A54
    m_hears_gun = {this, [](void* who) { return static_cast<CHUD*>(who)->show_weapons(false), true; }};   // @ 0x004F888C
    m_hears_burst = {this, [](void* who) { return static_cast<CHUD*>(who)->show_weapons(false), true; }};   // @ 0x004F9A28
    m_hears_life = {this, [](void* who) { return static_cast<CHUD*>(who)->show_energy(false), true; }};   // @ 0x004F88BC
    m_hears_hit = {this, [](void* who, bool without_reaction) { return static_cast<CHUD*>(who)->show_hit(without_reaction), true; }};
    m_hears_aeion = {this, [](void* who) { return static_cast<CHUD*>(who)->show_aeion(); }};
    if (!g_game) return;                                 // FIX (A): there is no game in some tests
    g_game->m_item_listeners.add(m_hears_items);
    g_game->m_second_gun_listeners.add(m_hears_second_gun);
    g_game->m_gun_listeners.add(m_hears_gun);
    g_game->m_burst_listeners.add(m_hears_burst);
    g_game->m_hit_listeners.add(m_hears_hit);
    g_game->m_life_listeners.add(m_hears_life);
    g_game->m_aeion_listeners.add(m_hears_aeion);
}

CHUD::~CHUD() {
    if (!g_game) return;
    g_game->m_item_listeners.remove(m_hears_items);
    g_game->m_second_gun_listeners.remove(m_hears_second_gun);
    g_game->m_gun_listeners.remove(m_hears_gun);
    g_game->m_burst_listeners.remove(m_hears_burst);
    g_game->m_hit_listeners.remove(m_hears_hit);
    g_game->m_life_listeners.remove(m_hears_life);
    g_game->m_aeion_listeners.remove(m_hears_aeion);
}

void CHUD::hear_of_item(const ItemChange& change) {
    switch (change.item) {
        case "ITEM_ADN"_name: show_dna(); break;
        case "ITEM_MAX_LIFE"_name: show_energy(false); break;
        case "ITEM_WEAPON_WAVE_BEAM"_name: case "ITEM_WEAPON_SPAZER_BEAM"_name: case "ITEM_WEAPON_PLASMA_BEAM"_name: case "ITEM_WEAPON_ICE_BEAM"_name:
        case "ITEM_WEAPON_GRAPPLE_BEAM"_name: case "ITEM_WEAPON_SUPER_MISSILE_MAX"_name:
            if (m_menu) m_menu->show_weapons(false);
            break;
        default: break;
    }
}

void CHUD::show_energy(bool always) {
    if (const CLifeComponent* const life = life_of_player()) show_energy(life->m_life, life->m_most, always);
}

void CHUD::show_energy(float energy, float most, bool always) {
    if (!always && !(m_energy - kNear > energy) && m_energy + kNear >= energy) return;
    m_energy = energy;
    if (m_menu) m_menu->set_energy(energy, most);         // FIX (A): the original reads through null
}

// The bar has 140 steps for all of 2200, and only the most is brought to one of them.
bool CHUD::show_aeion() {
    const CSpecialEnergyComponent* const aeion = aeion_of_player();
    if (!aeion || !m_menu) return true;                  // FIX (A), of the menu: the original reads through null
    constexpr float kAll = 0x1.dca01ep-12f, kSteps = 140, kStep = 0x1.d41d42p-8f;   // 1 / 2200, 1 / 140
    const float most = std::floor(0.5f + aeion->most() * kAll * kSteps) * kStep;
    m_menu->set_aeion(aeion->amount() * kAll * kSteps * kStep, most);
    return true;
}

// What goes on harming her shows nothing. Nor does low energy: nothing was found that sets either of its two values. docs/menus.md, "The HUD".
void CHUD::choose_harm() { change_harm(m_harm_goes_on || m_energy - kNear > m_least_energy ? Harm::kGoesOn : m_energy_is_low ? Harm::kLowEnergy : Harm::kNone); }

void CHUD::change_harm(Harm next) {
    m_next_harm = next;
    if (!m_steps_harm) change_harm();
}

void CHUD::change_harm() {
    if (m_next_harm == Harm::kNothing) return;
    if (m_harm != m_next_harm) {
        if (m_harm == Harm::kLowEnergy) leave_low_energy();
        if (m_harm == Harm::kHit) m_hit_goes_on = -1;
        m_harm = m_next_harm;
        if (m_harm == Harm::kHit) m_hit_goes_on = m_hit_seconds;
    }
    m_next_harm = Harm::kNothing;
}

void CHUD::step_harm(float) {
    m_steps_harm = true;
    change_harm();
    for (int changes = 0; changes < 10 && m_harm != Harm::kNothing; ++changes) {
        if (m_harm == Harm::kLowEnergy) step_low_energy();
        if (m_harm == Harm::kGoesOn && !m_harm_goes_on) choose_harm();
        if (m_next_harm == Harm::kNothing) break;
        change_harm();
    }
    m_steps_harm = false;
}

// Not known to happen in the game; preserved. The light pulses.
void CHUD::step_low_energy() {
    if (!m_energy_is_low || m_energy - kNear > m_least_energy) return choose_harm();
    CDisplayObject* const light = harm_light(this);
    if (!light || light->is_fading()) return;
    paint(light, {0.6f, 0.2f, 0.2f, 1});
    light->fade_to({0, 0, 0, 1});
    light->start_fading(0.35f);
}

// The same.
void CHUD::leave_low_energy() {
    CDisplayObject* const light = harm_light(this);
    if (!light) return;
    paint(light, {0, 0, 0, 1});
    light->start_fading(-1);
}

// Each hit begins it anew, so what comes again and again keeps it red.
void CHUD::show_hit(bool without_reaction) {
    constexpr float kFades = 0.5f;                       // 0x007617B8, 0x007617BC
    const String curve("SqooooooszI");
    for (CDisplayObject* const part : {static_cast<CDisplayObject*>(m_energy_counter.get()), static_cast<CDisplayObject*>(m_tanks.get())}) {
        if (!part) continue;
        part->set_color({3, 0.25f, 0.25f, 1});           // 0x0079C524
        part->fade_to({1, 1, 1, 1});                     // 0x0079C63C
        part->start_fading(kFades);
        if (!without_reaction) part->shake(curve, 0.01f, 0.5f);
    }
    CDisplayObject* const light = without_reaction ? nullptr : harm_light(this);   // an empty container: nothing is seen of it
    if (!light) return;
    light->set_color({1, 0.4f, 0.4f, 1});
    light->fade_to({0, 0, 0, 1});
    light->start_fading(kFades);
    m_hit_seconds = 0.5f;
    change_harm(Harm::kHit);
}

// Left out: that it waits while the pause menu is open (its +0x151).
void CHUD::step(float seconds) {
    if (m_menu && g_menus && !g_menus->m_pauses_game && !g_menus->m_pauses_game_too) {
        if ((m_next_harm == Harm::kNothing ? m_harm : m_next_harm) == Harm::kNone) choose_harm();
        step_harm(seconds);
        step_cancel_cross();
        step_ability_signs();
        const CAbilityComponent* const part = abilities_of_player();
        if (part && part->m_disabled_for > 0) show_abilities();
    }
    CDisplayObjectContainer::step(seconds);
}

void CHUD::on_entered(const WidgetEvent& event) {
    CDisplayObjectContainer::on_entered(event);
    if (event.m_widget.get() != this) return;
    const auto* const status = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(this, "UpperComposition"), "StatusComposition");
    keep_part(m_tanks, status, "EnergyTanksContainerComposition");
    keep_part(m_energy_counter, status, "EnergyCounter");
    for (size_t kind = 0; kind < m_ammo.size(); ++kind) {
        keep_part(m_ammo[kind].m_icon, status, kAmmo[kind].m_icon);
        keep_part(m_ammo[kind].m_counter, status, kAmmo[kind].m_counter);
        keep_part(m_ammo[kind].m_selection, status, kAmmo[kind].m_selection);
    }
    find_ability_signs();
}

void CHUD::find_ability_signs() {
    const auto* const cross = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(this, "UpperComposition"), "SpecialAbilitiesIconsComposition"), "AbilitiesSelector");
    for (size_t i = 0; i < kAbilities; ++i) keep_part(m_ability_signs[i].m_parts, cross, kAbilityLooks[i].m_name);
    static constexpr const char* kCorners[] = {"TL", "TR", "BL", "BR"};
    for (size_t i = 0; i < m_corners.size(); ++i) {
        keep_part(m_cancel_signs[i], cross, std::string("Cancel") + kCorners[i]);
        paint(m_cancel_signs[i].get(), {4, 0, 0, 1});
        keep_part(m_corners[i], cross, std::string("Closure") + kCorners[i]);
    }
}

// One that isn't ported is one that she lacks.
void CHUD::show_abilities() {
    const CAbilityComponent* const part = abilities_of_player();
    if (!part) return;
    bool has_any = false;
    for (size_t i = 0; i < kAbilities; ++i) {
        AbilitySign& sign = m_ability_signs[i];
        const AbilityLook& look = kAbilityLooks[i];
        const CAbility* const its = part->ability(StringId(look.m_name));
        const bool has = its && its->is_unlocked();
        has_any = has_any || has;
        if (i == 1) paint(m_corners[0].get(), has ? kHasIt : kHasNone);
        if (i == 2) paint(m_corners[1].get(), has ? kHasIt : kHasNone);
        if (i == 3) paint(m_corners[2].get(), has ? kHasIt : kHasNone), paint(m_corners[3].get(), has ? kHasIt : kHasNone);
        const bool chosen = has && its == part->m_chosen, blinks = its && !its->is_on() && part->m_disabled_for > 0;
        if (auto* const frame = part_of<CSprite>(sign.m_parts.get(), "Frame")) {
            frame->set_color(chosen ? Color{1, 1, 1, 1} : has ? kHasIt : kHasNone);
            frame->set_picture(String(chosen ? "ButtonSpecialHabilities_Selected" : "ButtonSpecialHabilities_Normal"));
        }
        if (auto* const icon = part_of<CDisplayObject>(sign.m_parts.get(), "Icon")) {
            if (!blinks) icon->set_enabled(has);
            const Color& color = look.m_colors[!has || its->state() < CAbility::kReady ? 0 : its->is_on() ? 2 : 1];
            if (blinks) {
                const Color &dark = kAbilityLooks[0].m_colors[0], its_own = between(dark, kTaken, ease(there_and_back(crt::canonical(part->m_disabled_for * kTakenRate))));
                if (icon->is_fading()) icon->fade_to(its_own);
                else icon->set_color(its_own);
            } else if (has && icon->is_fading()) icon->fade_to(color);
            else if (has) icon->set_color(color);
        }
        if (blinks) continue;                            // the glow of one that the blow ended stays as it was
        if (has && its->is_on()) {
            glow(sign, look, *its);
            continue;
        }
        for (const char* const name : {"FX_Static", "FX_Dynamic"})
            if (auto* const fx = part_of<CDisplayObject>(sign.m_parts.get(), name)) fx->set_enabled(false);
        sign.m_frame = sign.m_steps = 0;
    }
    if (m_menu) m_menu->show_abilities(has_any);
}

// Only with two or more that she has, used or not. The hum gets louder as it grows.
void CHUD::step_cancel_cross() {
    constexpr int kPictures = 14;
    constexpr float kEach = 0x1.249248p-4f;              // a 14th. The original has the 13 products, from 0x004F8050 on
    const CAbilityComponent* const part = abilities_of_player();
    if (!part) return;
    const auto& its = CTunableAbilityComponent::s_tunable;
    const auto owned = std::ranges::count_if(part->m_abilities, [](const auto& each) { return each->is_unlocked(); });
    const float from = its.hold_to_start_deactivating_all;
    const float share = owned > 1 ? crt::canonical(crt::canonical(part->m_button_seconds - from) / crt::canonical(its.hold_to_complete_deactivating_all - from)) : 0.0f;
    const bool fills = share > 0;
    if (fills) m_cancel_hum.play("generic/cancelpowers_hum.wav", share), m_cancel_hum.keep_pitch();
    else m_cancel_hum.fade(0.1f), m_cancel_hum = {};     // once
    for (const auto& each : m_cancel_signs)
        if (each.get()) each.get()->set_enabled(fills);
    if (!fills || share > 1) return;
    int picture = 0;
    while (picture < kPictures - 1 && share >= crt::canonical(float(picture + 1) * kEach)) ++picture;
    const String name((std::string(picture < 10 ? "Cancel0" : "Cancel") + std::to_string(picture)).c_str());
    for (const auto& each : m_cancel_signs)
        if (each.get()) each.get()->set_picture(name);
}

void CHUD::step_ability_signs() {
    const CAbilityComponent* const part = abilities_of_player();
    if (!part) return;
    for (size_t i = 0; i < kAbilities; ++i) {
        AbilitySign& sign = m_ability_signs[i];
        const CAbility* const its = part->ability(StringId(kAbilityLooks[i].m_name));
        if (!its || !its->is_on()) continue;
        glow(sign, kAbilityLooks[i], *its);
        if (its->state() == CAbility::kActive && ++sign.m_steps == 2) sign.m_frame = (sign.m_frame + 1) % kGlowFrames, sign.m_steps = 0;
    }
}

void CHUD::refuse_ability(const StringId& name, bool too_little, bool cannot_stop) {
    if (m_abilities_are_taken) begin_sound({.file = StringId("actors/autoad/autoad_deactiv_cannot.wav"), .volume = 0.45f, .group = sound::kMenus});
    else if (too_little || cannot_stop) begin_sound({.file = StringId("actors/samus/no_energy.wav"), .volume = 0.25f, .pitch = 0.8f, .group = sound::kMenus});
    for (size_t i = 0; i < kAbilities; ++i) {
        if (name != StringId(kAbilityLooks[i].m_name)) continue;
        auto* const icon = part_of<CDisplayObject>(m_ability_signs[i].m_parts.get(), "Icon");
        if (!icon) return;
        icon->set_color({1, 0, 0, 1});                       // 0x0079C65C
        icon->fade_to(kAbilityLooks[0].m_colors[cannot_stop ? 2 : 0]);   // the darker one is the same for all four: 0x0079C64C
        icon->start_fading(0.5f);
    }
}

void CHUD::take_abilities() {
    m_abilities_are_taken = true;
    if (m_menu) m_menu->shake_abilities();                   // FIX (A): the original reads through null
}

// The kind that a shot would use up now stands out.
void CHUD::show_weapons(bool at_once) {
    if (m_menu) m_menu->show_weapons(at_once);
}

void CHUD::show_dna() {
    static const StringId kInventory("PLAYER_INVENTORY"), kDna("ITEM_ADN");
    if (!g_game || !m_menu || !m_menu->m_dna.m_text.get()) return;   // FIX (A), of the menu: the original reads through null
    float amount = 0;
    g_game->m_board.get(kInventory.hash(), kDna, &amount);
    m_menu->set_dna(amount);
}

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
        case "UpdatePlayerSpecialEnergy"_name: show_aeion(); break;
        case "UpdateSecondaryGunsInfo"_name: show_ammo(); break;
        case "UpdateDNACounter"_name: show_dna(); break;
        case "UpdateWeaponsSelector"_name: show_weapons(true); break;
        case "UpdateAbilitySelector"_name: show_abilities(); break;
        case "OnContinuousDamageStart"_name:
            if (!m_harm_goes_on) m_harm_goes_on = true, choose_harm();
            break;
        case "OnContinuousDamageEnd"_name: case "ResetContinuousDamage"_name:
            if (m_harm_goes_on) m_harm_goes_on = false, choose_harm();
            break;
        case "StartImpactDamageAnimation"_name: m_hit_seconds = arguments->number(0), change_harm(Harm::kHit); break;
        case "OnPlayerDead"_name: break;
        default: log_once("Scripts call functions of the HUD that do nothing yet");
    }
    return NoAnswer{};
}

}  // namespace msr::game
