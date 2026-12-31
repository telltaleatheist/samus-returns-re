// The game itself, without a window, in Area 2: Samus takes the Lightning Armor from its statue. It and the Scan Pulse are chosen by a gamepad's directional pad and by the keyboard's arrow
// keys, and switched on and off by their button. While it is on she shines green, and hits, a creature and thorns cost her Aeion instead of energy; without Aeion it goes off, and a
// hit hurts again. The ball has it too. With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"
#include "new_item_page.h"

#include "game/combat/damage_source.h"
#include "game/menus/hud.h"
#include "game/menus/menu_looks.h"
#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/cutscene.h"
#include "game/world/energy_shield.h"
#include "game/world/fx_component.h"
#include "game/world/samus_model.h"
#include "game/world/special_energy_component.h"
#include "platform/system/close_request.h"

namespace {

constexpr const char *kLevel = "s028_area2c", *kItem = "LE_SpecialAbility_EnergyShield", *kArmor = "ITEM_SPECIAL_ENERGY_ENERGY_SHIELD";

constexpr Vector3 kFree{5421, -2200, 0};             // left of the statue

bool is_in_level() { return std::string(kLevel) == g_game->m_scenario.c_str() && !g_game->m_scenario_is_loading; }

void press(const std::string& control, bool down) {
    if (control.starts_with("key ")) {
        SDL_Event key{};
        key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        key.key.scancode = SDL_GetScancodeFromName(control.c_str() + 4), key.key.down = down;
        SDL_PushEvent(&key);
        return;
    }
    const size_t which = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
    SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[which][0]), down);
    SDL_UpdateJoysticks();
}
// A short press, from that step on.
void tap(const std::string& control, uint32_t since, uint32_t from) {
    if (since == from || since == from + 4) press(control, since == from);
}

CAbilityComponent& its_abilities() { return *dynamic_cast<CAbilityComponent*>(who().part(StringId("ABILITY"))); }
std::string chosen() { return its_abilities().m_chosen ? its_abilities().m_chosen->m_kind->m_name.c_str() : ""; }
bool is_on() { return lightning_armor_of_player() && lightning_armor_of_player()->state() == CAbility::kActive; }
bool is_ball() { return &who() == game_entities().m_second_player.get(); }
HitResult hit(float damage, CEntity* by = nullptr) {
    Hit one;
    one.m_damage = damage, one.m_by = by;
    return life().hit(one);
}
CEntity* creature(const char* kind) {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->way(Way::kAI) && one->on && std::string(one->actor_class->name.c_str()) == kind) return one;
    return nullptr;
}
std::vector<std::string> asked;                      // the sounds, since they were looked at
bool is_heard(const char* begins) {
    const bool found = std::ranges::any_of(asked, [&](const std::string& each) { return each.starts_with(begins); });
    asked.clear();
    return found;
}
constexpr const char *kChosen = "actors/samus/ener_select_0", *kRefused = "actors/samus/no_energy.wav", *kPulse = "actors/samus/ener_sonar.wav";
// Of an ability's icon in the HUD, of which our one view has the panel.
const CDisplayObject* icon(size_t which) { return hud_in_play() ? part_of<CDisplayObject>(hud_in_play()->m_ability_signs[which].m_parts.get(), "Icon") : nullptr; }
float icon_red() { return icon(0) ? icon(0)->m_own.m_color.r : -1; }
float aeion() { return aeion_of(who())->amount(); }

const std::vector<Part> kParts = {
    {"the level", 900, [](uint32_t since) {
        if (!since) g_game->ask_for_scenario(String("c10_samus"), String(kLevel), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 60 || !is_in_level() || !one_called(kItem)) return false;
        script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", 1.0f});
        its_abilities().unlock_ability("ScanningPulse", true), its_abilities().choose_any();   // as its item does
        const Vector3 there = one_called(kItem)->place.place();
        put({there.x - 300, there.y, 0});
        return true;
    }},
    {"she takes it", 400, [](uint32_t since) {
        if (since == 100) save("statue");
        if (since > 120 && !(has(kArmor) > 0)) push(1, 0);
        if (!menu().m_message.m_is_open) return false;
        check(has(kArmor) == 1 && lightning_armor_of_player(), "she has the armor");
        check(chosen() == "EnergyShield", "and it is chosen at once: the script of its item says so");
        return true;
    }},
    {"the message", 400, [](uint32_t since) {
        if (since == 60) save("message");
        press_a(since > 200 && since % 8 < 4);
        return !menu().m_message.m_is_open;
    }},
    {"its page", 400, [](uint32_t since) {
        if (!since) check(is_on_new_page(menu()), "the message leads to the page with what is new");
        if (since == 30) save("page");
        press_a(since > 30 && since % 8 < 4 && !new_page_is_read(menu()));
        press_b(since % 8 < 4 && new_page_is_read(menu()));
        if (is_on_new_page(menu())) return false;
        press_a(false), press_b(false);
        return true;
    }},
    {"she chooses", 120, [](uint32_t since) {
        tap("up", since, 45);
        if (since == 45) asked.clear();
        if (since == 52) check(is_heard(kChosen), "that is heard"), check(chosen() == "ScanningPulse", "up on the directional pad chooses the Scan Pulse");
        tap("left", since, 55);
        if (since == 62) check(chosen() == "EnergyShield", "left the armor");
        tap("key Up", since, 65);
        if (since == 72) check(chosen() == "ScanningPulse", "the up arrow key chooses the Scan Pulse");
        tap("key Left", since, 75);
        if (since == 75) asked.clear();
        if (since == 82) check(is_heard(kChosen), "each time"), check(chosen() == "EnergyShield", "the left arrow key the armor");
        tap("right", since, 85), tap("down", since, 95);
        if (since == 102) check(!is_heard(kChosen) && chosen() == "EnergyShield", "right and down do nothing, as she hasn't those yet");
        return since == 102;
    }},
    {"the Scan Pulse", 200, [](uint32_t since) {
        tap("up", since, 5);
        if (since == 15) asked.clear();
        tap("a", since, 15);
        if (since == 90) {
            for (const std::string& each : asked) std::printf("  heard: %s\n", each.c_str());
            check(is_heard(kPulse), "the Scan Pulse is heard as it goes off");
        }
        tap("a", since, 100);
        if (since == 107) check(its_abilities().m_chosen->is_on() && is_heard(kRefused), "while it goes on another press is refused, which is heard"), check(icon_red() > 0.3f, "and its icon is red");
        if (since == 130) check(icon_red() < 0.1f, "for half a second");
        return since == 130;
    }},
    {"too little Aeion", 1500, [](uint32_t since) {
        static uint32_t over = 0;
        static int state = 0;
        if (!over && !its_abilities().m_chosen->is_on()) over = since, aeion_of(who())->set_amount(10), std::printf("  the pulse is over after %u steps more\n", since);
        if (!over) return false;
        const uint32_t then = since - over;
        if (then == 5) asked.clear(), state = its_abilities().m_chosen->state();
        tap("a", then, 5);
        if (then == 12) {
            save("refused");
            check(state == CAbility::kTooLittleAeion && !its_abilities().m_chosen->is_on() && is_heard(kRefused), "with too little Aeion it is refused, which is heard");
            check(icon_red() > 0.3f, "and its icon is red");
        }
        if (then == 35) check(icon_red() < 0.1f, "for half a second"), aeion_of(who())->fill();
        tap("left", then, 40);
        return then == 55;
    }},
    {"on and off", 200, [](uint32_t since) {
        static float before = 0;
        if (!since) before = aeion(), save("off");
        tap("a", since, 5);
        if (since == 60) save("on"), check(is_on() && aeion() == before && lightning_armor_of_player()->m_hum, "the button turns it on, which costs nothing, and it hums");
        tap("a", since, 65);
        if (since == 120) save("off_again"), check(!is_on() && !lightning_armor_of_player()->m_hum, "and off");
        tap("key L", since, 125);
        if (since == 140) check(is_on(), "L on the keyboard turns it on too");
        tap("key L", since, 145);
        if (since == 160) check(!is_on(), "and off");
        tap("key L", since, 165);
        return since == 190;
    }},
    {"hits", 200, [](uint32_t since) {
        static float before = 0, energy = 0;
        if (!since) {
            before = aeion(), energy = life().m_life;
            const HitResult first = hit(30), second = hit(30);
            std::printf("  hits: %d %d, %.2f energy and %.2f Aeion\n", int(first), int(second), double(energy - life().m_life), double(before - aeion()));
            check(first == HitResult::kShielded && second == HitResult::kShielded && life().m_life == energy && aeion() == before - 200, "a hit costs her 200 Aeion and no energy, and one right after it nothing");
        }
        if (since == 6) save("hit");
        if (since < 60) return false;
        hit(30);
        check(life().m_life == energy && aeion() == before - 400, "a second later one costs her as much again");
        return true;
    }},
    {"a creature", 400, [](uint32_t since) {
        static float before = 0, energy = 0;
        CEntity* const it = creature("moto");
        if (!since) before = aeion(), energy = life().m_life;
        if (it && since % 60 == 0) who().put_at(it->place.place());
        if (aeion() == before) return false;
        std::printf("  a moto after %u steps: %.1f Aeion\n", since, double(before - aeion()));
        check(life().m_life == energy, "a creature that touches her costs her Aeion and no energy");
        return true;
    }},
    {"her blow", 400, [](uint32_t since) {
        CEntity* const it = creature("moto");
        if (!it) return check(false, "there is a moto"), true;
        aeion_of(who())->fill();
        if (since < 100) return false;               // the armor pushed it, and it comes to itself
        if (since % 100 == 0) who().put_at({it->place.place().x - 100, it->place.place().y, 0}), who().place.take_angles({0, 1.5707964f, 0});
        tap("x", since % 100, 2);
        if (!action_has(who(), "Melee Damage")) return false;
        Hit one;
        one.m_damage = 30, one.m_by = it;
        const float before = aeion();
        if (lightning_armor_of_player()->keep_off(one) != HitResult::kCannotBeHurt) return false;   // out of the blow's reach: then the armor pushes it
        check(aeion() == before - 50, "a blow under way strikes who hits her, and then the hit costs no Aeion, only the blow does");
        return true;
    }},
    {"thorns", 400, [](uint32_t since) {
        static float before = 0, energy = 0;
        if (!since) aeion_of(who())->fill(), before = aeion(), energy = life().m_life, put(one_called("TG_Damage_Brambles_005")->place.place());
        if (since == 50) save("thorns");
        if (since < 60) return false;
        std::printf("  the thorns in 60 steps: %.1f Aeion, crackle %u\n", double(before - aeion()), lightning_armor_of_player()->m_crackle);
        check(life().m_life == energy && aeion() < before && lightning_armor_of_player()->m_crackle, "so do thorns, and that crackles");
        return true;
    }},
    {"the ball", 300, [](uint32_t since) {
        if (!since) put(kFree);
        if ((since >= 60 && since < 64) || (since >= 80 && since < 84)) push(0, -1);
        if (since < 200) return false;
        save("ball");
        check(is_ball() && is_on(), "it stays on as she becomes the ball");
        return true;
    }},
    {"no more Aeion", 200, [](uint32_t since) {
        static float energy = 0;
        if (!since) {
            energy = life().m_life;
            aeion_of(who())->set_amount(10);
            const HitResult result = hit(30);
            std::printf("  with 10 Aeion a hit of 30 took %.2f energy: %d\n", double(energy - life().m_life), int(result));
            check(!is_on() && aeion() == 0 && life().m_life < energy, "with too little Aeion a hit gets through, and it goes off");
        }
        if (since == 30) save("ball_without");
        tap("a", since, 40);
        if (since < 100) return false;
        check(!is_on() && is_heard(kRefused), "without Aeion it can't be turned on");
        return true;
    }},
};

void each_step() {
    if (wrong) request_close();                      // what follows would only go wrong too
}

const std::vector<Part>& parts() { return kParts; }

}  // namespace

int main() {
    on_sound_asked = [](const sound::Effect& what, const Vector3*, float, float) { asked.emplace_back(what.file.c_str()); };
    return play("lightning-armor-in-play", 4000, 30);
}
