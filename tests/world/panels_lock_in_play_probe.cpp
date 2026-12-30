// The game itself, without a window: Samus uses things that lock the HUD's panels, an elevator inside of an area, a place that fills up her missiles and a save station. While they are locked their panels are dimmed but
// for those that stay lit, and START opens nothing. Messages, a script, the first Metroid's DNA and her death lock them as well. After each they are clear again, and START opens the pause menu and closes it.
// Its pictures: before, elevator, missiles and station, each with the touch screen.
#include "panels_in_play.h"

#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace {

bool is_in(const char* level) { return g_game->m_scenario == StringId(level) && !g_game->m_scenario_is_loading; }
bool shine_as(const LitPanels& lit) {
    for (size_t i = 0; i < 4; ++i)
        if (menu().m_panel_light[i] != (lit[i] ? 1 : 0.5f) || (i < 3 && menu().m_of_play[i].get()->m_own.m_color.a != menu().m_panel_light[i])) return false;
    return menu().m_is_locked;
}

bool goes_to(uint32_t since, const char* level, const char* start) {
    if (since == 2) g_game->ask_for_scenario(String("c10_samus"), String(level), String(start), StringId("samus"), 0, String(""), String(""));
    return since > 100 && is_in(level) && is_free();
}

// From beside it into its middle, until the panels are locked; then START does nothing, and the panels are dimmed once half a second is over.
uint32_t locked_at = 0;
bool opened = false;
bool walks_into(uint32_t since, const CEntity& its, const LitPanels& lit, const char* what) {
    const float to = its.place.place().x;
    if (!since) locked_at = 0, opened = false;
    if (since <= 60 && since % 20 == 0) {                 // again once the ground there is in play
        const auto ground = [&its](float beside) { return ground_under(who(), {its.place.place().x + beside, its.place.place().y + 200, 0}).y; };
        for (const float beside : {400.0f, -400.0f, 300.0f, -300.0f, 220.0f, -220.0f})
            if (std::fabs(ground(beside) - ground(0)) < 150) {
                put({to + beside, its.place.place().y + 200, 0}, beside > 0 ? -1 : 1);
                break;
            }
    }
    if (since == 80) check(are_clear(), std::string(what) + ": beside it the panels are clear");
    if (since > 90 && !locked_at && std::fabs(at().x - to) > 30) push(at().x < to ? 1 : -1, 0);
    if (!locked_at && menu().m_is_locked) locked_at = since;
    if (!locked_at) return false;
    const uint32_t then = since - locked_at;
    press(kStart, then >= 4 && then < 8);
    opened |= menu().m_state == CIngameMenu::kPause || menu().m_next_state == CIngameMenu::kPause;
    if (then < 18) return false;
    check(!opened && menu().m_is_locked, std::string(what) + ": START opens nothing as she uses it");
    check(shine_as(lit), std::string(what) + ": its panels are dimmed but for those that stay lit");
    save(what);
    return true;
}

// A message that locks them: it comes, is answered by A, and goes.
bool tells(uint32_t since, const char* function, std::initializer_list<script::ScriptValue> with, const char* lit, const char* what) {
    static uint32_t over = 0;
    if (!since) over = 0, locks_seen(), script::call(function, with);
    press_a(since > 20 && since % 8 < 4 && menu().m_message.m_is_open);
    if (since < 20 || menu().m_message.m_is_open) return false;
    if (!over) {
        over = since;
        const std::string seen = locks_seen();
        check(seen == std::string(lit) + " -", std::string(what) + ": it locks them, and they are free as it goes: " + seen);
    }
    return comes_out(since - over, what);
}

CBossAIComponent* metroid() {
    for (const auto& each : static_cast<Scenario*>(game_entities().m_scenario)->m_metroid_groups)
        for (const EntityHandle& one : each.get() ? each.get()->m_made : std::vector<EntityHandle>{})
            if (CEntity* const its = one.get())
                if (auto* const ai = dynamic_cast<CBossAIComponent*>(its->way(Way::kAI))) return ai;
    return nullptr;
}

const std::vector<Part> kParts = {
    {"to Area 6", 900, [](uint32_t since) { return goes_to(since, "s060_area6", "ST_FromArea06C_01"); }},
    {"beside the elevator", 100, [](uint32_t since) {
        if (since == 50) save("before");
        push(1, 0);
        return since > 60;
    }},
    {"the elevator", 400, [](uint32_t since) { return walks_into(since, *one_called("LE_Platform_Elevator_FromArea06C_01"), {}, "elevator"); }},
    {"it goes up", 1200, [](uint32_t since) {
        press_a(!is_in("s067_area6c") && since % 8 < 4 && menu().m_message.m_is_open);
        return comes_out(is_in("s067_area6c") ? std::max(since, 1u) : 0, "elevator");
    }},
    {"to the surface", 900, [](uint32_t since) { return goes_to(since, "s000_surface", "ST_SaveStation_004"); }},
    {"the missiles", 500, [](uint32_t since) {
        if (!since) static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_WEAPON_MISSILE_CURRENT"), 3);
        return walks_into(since, *one_called("LE_AmmoRecharge_002"), {.upper = true}, "missiles");
    }},
    {"she has all", 1500, [](uint32_t since) {
        press_a(since % 8 < 4 && menu().m_message.m_is_open);
        return comes_out(since, "missiles");
    }},
    {"the save station", 500, [](uint32_t since) { return walks_into(since, *one_called("LE_SaveStation_004"), {}, "station"); }},
    {"it has saved", 1200, [](uint32_t since) {
        press_a(since % 8 < 4 && menu().m_message.m_is_open);
        return comes_out(since, "station");
    }},
    {"no DNA for a seal", 400, [](uint32_t since) { return tells(since, "GUI.LaunchMessage", {"#GUI_USEDNA_CANNOTUSE", "guicallbacks.OnElevatorUseMessageDeclined", ""}, "0100", "no DNA"); }},
    {"a tank", 900, [](uint32_t since) { return tells(since, "GUI.LaunchMessageItemAdquired", {"A tank", ""}, "0000", "tank"); }},
    {"a script", 400, [](uint32_t since) {
        if (!since) script::call("Game.HUDAvailabilityGoOff", {false, true, false, false});
        if (since == 30) check(shine_as({.lower = true}), "a script locks them");
        if (since > 30 && since < 60) press(kStart, since < 35);       // nothing but the lock keeps it from her
        if (since == 60) check(menu().m_state == CIngameMenu::kPlay && !menu().m_is_changing, "script: START opens nothing"), script::call("Game.HUDAvailabilityGoOn");
        return since >= 60 && comes_out(since - 60, "script");
    }},
    {"the Metroid", 900, [](uint32_t since) {
        if (!since) put(one_called("TG_Intro_Alpha")->place.place());
        const CBossAIComponent* const its = metroid();
        static uint32_t met = 0;
        if (!met && its && its->m_fights && menu().m_state == CIngameMenu::kPlay) met = since;
        return met && since > met + 60;
    }},
    {"it is dead", 2500, [](uint32_t since) {
        CBossAIComponent* const its = metroid();
        if (!since) locks_seen();
        if (its && since % 30 == 0 && !life_of(*its->entity)->is_dead()) {
            Hit hit;
            hit.m_damage = 100, hit.m_kinds = kMissile, hit.m_by = &who();
            hit.m_touched = dynamic_cast<CCollisionComponent*>(its->entity->way(Way::kCollision))->find_kind(StringId("core"));
            life_of(*its->entity)->hit(hit);
        }
        static uint32_t gone = 0;
        static std::string seen;
        seen += locks_seen();
        if (!gone && has("ITEM_ADN") >= 1 && !menu().m_is_locked && is_free()) gone = since, check(seen.find("1100") != std::string::npos, "the Metroid's DNA locks them: " + seen);
        return gone && comes_out(since - gone, "DNA");
    }},
    {"she dies", 1500, [](uint32_t since) {
        static bool died = false;
        static uint32_t back = 0;
        if (since == 1) lock_panels(), life().set_life(0, true);
        died |= life().is_dead();
        press_a(since % 8 < 4 && died && !back);
        if (!back && died && since > 60 && !g_game->m_scenario_is_loading && !life().is_dead() && is_free()) back = since;
        return back && comes_out(since - back, "death");
    }},
};
const std::vector<Part>& parts() { return kParts; }
void each_step() {}

}  // namespace

int main() { return play("panels-lock-in-play", 14000, 31); }
