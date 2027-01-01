#include "upgrades/hud/values.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string>

#include "crt/arm_float.h"
#include "game/base/string_id.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/hud.h"
#include "game/menus/ingame_menu.h"
#include "game/world/ability.h"
#include "game/world/ability_component.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/menus/effects.h"
#include "game/menus/tutorial_window.h"
#include "game/text/texts.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/gun_component.h"
#include "upgrades/hud/words.h"

namespace msr::hud {

using namespace game;

namespace {

constexpr float kNear = 0x1.4f8b58p-17f;   // as the menu writes the energy
constexpr const char* kAbilities[] = {"ScanningPulse", "EnergyShield", "EnergyWave", "PhaseDisplacement"};
constexpr const char* kBeams[] = {"PowerBeam", "IceBeam", "WaveBeam", "SpazerBeam", "PlasmaBeam", "grapplebeam"};
constexpr const char* kBeamTexts[] = {"HUD_BEAM_POWER", "HUD_BEAM_ICE", "HUD_BEAM_WAVE", "HUD_BEAM_SPAZER", "HUD_BEAM_PLASMA", "HUD_BEAM_GRAPPLE"};
constexpr const char* kAbilityTexts[] = {"GUI_SPECIALABILITIES_SCANNINGPULSE_TITLE", "GUI_SPECIALABILITIES_ENERGYSHIELD_TITLE", "GUI_SPECIALABILITIES_ENERGYWAVE_TITLE", "GUI_SPECIALABILITIES_PHASEDISPLACEMENT_TITLE"};

// How much is seen of what lies in it: its own and all its parents'.
float seen_in(const CDisplayObject* part) {
    float all = part ? 1.0f : 0.0f;
    for (; part; part = part->m_parent) all *= part->m_own.m_enabled && part->m_own.m_visible ? std::clamp(part->m_own.m_color.a, 0.0f, 1.0f) : 0.0f;
    return all;
}
Tint tint(const CDisplayObject* part) {
    if (!part || !part->m_own.m_enabled) return {1, 1, 1, 0};
    const Color& c = part->m_own.m_color;
    return {std::clamp(c.r, 0.0f, 1.0f), std::clamp(c.g, 0.0f, 1.0f), std::clamp(c.b, 0.0f, 1.0f), std::clamp(c.a, 0.0f, 1.0f)};
}
int whole(float number) { return crt::to_s32(std::floor(number + 0.5f)); }

float shakes_for(CDisplayObject* part) {
    const auto* const shake = part ? static_cast<const ShakeEffect*>(part->effect(ShakeEffect::kName)) : nullptr;
    return shake && !shake->is_over() ? shake->m_time : -1;
}

void read_abilities(const CHUD& hud, const CEntity& player, HudValues& out) {
    const CAbilityComponent* const part = abilities_of(player);
    if (const auto& its = CTunableAbilityComponent::s_tunable; part && std::ranges::count_if(part->m_abilities, [](const auto& each) { return each->is_unlocked(); }) > 1)   // as the original's cross grows
        out.ends_all = std::clamp((part->m_button_seconds - its.hold_to_start_deactivating_all) / (its.hold_to_complete_deactivating_all - its.hold_to_start_deactivating_all), 0.0f, 1.0f);
    for (size_t i = 0; part && i < out.abilities.size(); ++i) {
        const CAbility* const its = part->ability(StringId(kAbilities[i]));
        const auto* const sign = hud.m_ability_signs[i].m_parts.get();
        HudValues::Ability& to = out.abilities[i];
        to.is_there = its && its->is_unlocked();
        if (!to.is_there || !sign) continue;
        to.is_chosen = its == part->m_chosen, to.is_on = its->is_on();
        if (auto* const icon = part_of<CDisplayObject>(sign, "Icon")) {
            to.color = tint(icon);
            const Effect* const fade = icon->effect(StringId("FadeFX"));   // is_fading() would make one
            to.changes = (!to.is_on && part->m_disabled_for > 0) || (fade && !fade->is_over());
        }
        if (to.is_on) to.glow = tint(part_of<CDisplayObject>(sign, "FX_Static")).a;
    }
}

template <class T>
T of_game(const char* name, T value) {
    g_game->m_board.get(StringId("GAME").hash(), StringId(name), &value);
    return value;
}

}  // namespace

HudValues read_hud() {
    HudValues out;
    const auto* const menu = g_game ? static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    const CHUD* const hud = hud_in_play();
    const CEntity *const player = g_game ? game_entities().m_player.get() : nullptr, *const samus = g_game ? game_entities().m_first_player.get() : nullptr;
    if (!menu || !hud || !player) return out;
    out.is_there = true;
    const auto parent = [](const CDisplayObject* part) { return part ? part->m_parent : nullptr; };
    CText* const energy = menu->m_energy.m_text.get();
    out.upper_seen = seen_in(parent(energy));
    out.lower_seen = seen_in(parent(menu->m_metroids.m_text.get()));
    const int all = crt::to_s32(std::ceil(menu->m_energy.m_shown - kNear));
    out.energy = std::max(all, 0) % 100, out.tanks = std::max(all, 0) / 100;
    out.most_tanks = std::clamp((whole(menu->m_energy.m_most) - 99) / 100, 0, int(menu->m_energy_tanks.size()));
    out.energy_color = tint(energy);
    out.shakes_for = shakes_for(energy);

    const auto* const guns = samus ? dynamic_cast<const CGunComponent*>(samus->way(Way::kGun)) : nullptr;
    const auto* const here = dynamic_cast<const CGunComponent*>(player->way(Way::kGun));   // as the ball she has Power Bombs in hand
    const CGun *const gun = guns ? guns->m_gun : nullptr, *const in_use = here ? here->in_use() : nullptr;
    out.is_ball = player != samus;
    out.place = {player->place.place().x, player->place.place().y};
    if (gun) out.shot_at = gun->m_fired_at;
    for (size_t i = 0; gun && i < std::size(kBeams); ++i)
        if (gun->m_name == StringId(kBeams[i])) out.beam = Beam(i);
    for (size_t i = 0; i < out.ammo.size(); ++i) {
        const HudNumber& its = menu->m_ammo[i];
        const CText* const text = its.m_text.get();
        out.ammo[i] = {text && text->m_own.m_enabled, its.m_shown >= its.m_most, in_use && in_use->m_name == StringId(kAmmo[i].m_gun), whole(its.m_shown)};
    }

    out.aeion_seen = seen_in(menu->m_aeion_parts.get());
    if (const float most = menu->m_aeion.m_most; most > 0) out.aeion = std::clamp(menu->m_aeion.m_shown / most, 0.0f, 1.0f), out.aeion_before = std::clamp(menu->m_aeion_before / most, 0.0f, 1.0f);
    const std::array<ReserveTank, 3> order{ReserveTank::kEnergy, ReserveTank::kMissiles, ReserveTank::kAeion};
    for (size_t i = 0; i < order.size(); ++i) out.reserve[i] = {menu->m_tank_signs[size_t(order[i])].m_is_there, menu->m_tank_signs[size_t(order[i])].m_is_full};

    out.abilities_seen = seen_in(menu->m_abilities.get());
    out.abilities_shake_for = shakes_for(menu->m_abilities.get());
    read_abilities(*hud, *player, out);

    out.metroids = whole(menu->m_metroids.m_shown);
    const auto* const info = parent(menu->m_metroids.m_text.get());
    out.detector_still = tint(part_of<CDisplayObject>(info, "MetroidRadar")).a;
    out.detector = tint(part_of<CDisplayObject>(info, "MetroidRadarColor"));
    out.detector_light = tint(part_of<CDisplayObject>(info, "MetroidFlare"));
    out.dna = whole(menu->m_dna.m_shown);
    if (const CSprite* const icon = menu->m_seal_icon.get(); icon && icon->m_own.m_enabled) out.seal_has = whole(menu->m_seal_dna.m_shown), out.seal_wants = of_game("CurrentDNAMechMax", 0);
    if (const TutorialWindow* const lesson = g_tutorial_window; lesson && lesson->m_is_there && !(lesson->m_is_fading && !lesson->m_fades_in))
        if (const auto* const top = lesson->m_pieces[TutorialWindow::kTopLeft].get()) out.lesson_top = top->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y + (top->m_parent ? top->m_parent->m_own.place_of_edge(Edge::kOrigin, Edge::kOrigin).y : 0);
    return out;
}

std::u32string name_of(Beam beam) {
    if (!text::g_own_text || !text::g_texts) return {};
    const char* const key = kBeamTexts[size_t(beam)];
    const std::u16string own = text::g_own_text(key, text::g_texts->language());
    return name_in_capitals(own.empty() ? text::g_own_text(key, text::kEnglish) : own);
}
std::u32string name_of_ability(size_t which) { return name_in_capitals(text::g_texts ? text::g_texts->find(StringId(kAbilityTexts[which])) : std::u16string()); }

}  // namespace msr::hud
