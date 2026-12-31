// The game itself, without a window, with Ridley on the surface: in the middle of his fight START, and behind the menu's second button the page with the gift bags. By a gamepad's buttons and by keys a refill of
// each kind is used, and what would do nothing isn't. The button itself shows a bag, how many wait, and pulses while one is new. The fight waits meanwhile and goes on after it. A death brings back what was used since the checkpoint, and what is saved as used stays so.
#include "ridley_in_play.h"
#include "both_screens.h"

#include "game/menus/ingame_menu.h"
#include "game/menus/panels_lock.h"
#include "game/world/special_energy_component.h"
#include "platform/input/controls.h"
#include "upgrades/gift_bags.h"
#include "upgrades/gift_button.h"
#include "upgrades/gift_page.h"
#include "upgrades/one_view.h"

namespace {

using Bags = std::vector<std::pair<Gift, int>>;
constexpr float kMost = 1099;

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
const GiftPage& page() { return *g_gift_page; }
bool is_in(int32_t state) { return menu().m_state == state && !menu().m_is_changing; }
bool plays_on() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
bool second_is_chosen() { return menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseAmiibo]; }

float has(const char* item) { return items_of_player()->amount(StringId(item)); }
float missiles() { return has("ITEM_WEAPON_MISSILE_CURRENT"); }
float bombs() { return has("ITEM_WEAPON_POWER_BOMB_CURRENT"); }
float aeion() { return aeion_of_player()->amount(); }
bool are_held(const Bags& wanted) {
    std::array<int, kGifts> all{};
    for (const auto& [gift, number] : wanted) all[size_t(gift)] = number;
    return g_gift_bags->book().held == all;
}
bool is_listed(const std::vector<Gift>& wanted, size_t chosen, const char* says) { return page().is_open() && page().kinds() == wanted && page().chosen() == chosen && page().says() == says; }

SDL_Joystick* made_up_pad() {
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"), SDL_SetHint(SDL_HINT_JOYSTICK_MFI, "0");   // none of the ones on the desk
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_VirtualJoystickDesc what;
    SDL_INIT_INTERFACE(&what);
    what.type = SDL_JOYSTICK_TYPE_GAMEPAD, what.naxes = SDL_GAMEPAD_AXIS_COUNT, what.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const bool ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD) && keyboard->start();
    SDL_Joystick* const its = ready ? SDL_OpenJoystick(SDL_AttachVirtualJoystick(&what)) : nullptr;
    check(its, "SDL has a made-up gamepad");
    if (its)
        for (const auto trigger : {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) SDL_SetJoystickVirtualAxis(its, trigger, SDL_JOYSTICK_AXIS_MIN);
    return its;
}

// A control of the gamepad by its name, or "key " and that of a key.
void press(const std::string& control, bool down) {
    static SDL_Joystick* const pad = made_up_pad();
    if (control.starts_with("key ")) {
        SDL_Event key{};
        key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        key.key.scancode = SDL_GetScancodeFromName(control.c_str() + 4), key.key.down = down;
        return keyboard->handle_event(key);
    }
    if (!pad) return;
    if (control == "stick up" || control == "stick down") {
        SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_LEFTY, Sint16(!down ? 0 : control == "stick up" ? -32767 : 32767));
    } else {
        const size_t at = size_t(std::find_if(kControls.begin(), kControls.end(), [&](const ControlDefault& each) { return control == each.name; }) - kControls.begin());
        SDL_SetJoystickVirtualButton(pad, gamepad_source(ControlSettings{}.buttons[at][0]), down);
    }
    SDL_UpdateJoysticks();
}

// One after the other, each as the menu has come to rest; and whether all of it is done, and at rest again.
bool presses(uint32_t since, const std::vector<const char*>& controls) {
    static size_t at = 0;
    static uint32_t last = 0;
    if (since == 0) at = 0, last = 0, press("a", false);
    if (at && since == last + 2) press(controls[at - 1], false);
    if (since < last + 12 || menu().m_is_changing) return false;
    if (at == controls.size()) return true;
    press(controls[at++], true), last = since;
    return false;
}

// What she has is less than it can be, of each.
void uses_up() {
    life_of(her())->m_most = kMost, life_of(her())->set_life(40, true);
    aeion_of_player()->set_amount(100);
    auto& items = *static_cast<CInventoryComponent*>(her().way(Way::kInventory));
    items.set(StringId("ITEM_WEAPON_MISSILE_CURRENT"), 3), items.set(StringId("ITEM_WEAPON_POWER_BOMB_CURRENT"), 1);
}
void puts_bags(const Bags& bags) {
    GiftBook book = g_gift_bags->book();
    book.held = {}, book.looked_at = {};
    for (const auto& [gift, number] : bags) book.of(gift) = number;
    write_gifts(g_game->m_board, book);
}
const Bags kAll{{Gift::kEnergy, 2}, {Gift::kMissiles, 1}, {Gift::kSuperMissiles, 1}, {Gift::kPowerBombs, 1}, {Gift::kAeion, 1}, {Gift::kFusionMode, 1}};
const std::vector<Gift> kListed{Gift::kEnergy, Gift::kMissiles, Gift::kSuperMissiles, Gift::kPowerBombs, Gift::kAeion, Gift::kFusionMode};

const CSprite& theirs() { return *menu().m_pause_buttons[CIngameMenu::kPauseAmiibo].m_badge; }
bool has_their_sign() { return theirs().m_own.m_enabled && !(g_gift_button->sign() && g_gift_button->sign()->m_own.m_enabled) && !(g_gift_button->number() && g_gift_button->number()->m_own.m_enabled); }
// Our bag, and that number beside it; "" for none.
bool has_our_sign(const char* number) {
    const CSprite* const sign = g_gift_button->sign();
    const CLabel* const label = g_gift_button->number();
    if (!sign || !label || !sign->m_own.m_enabled || !sign->m_drawn || theirs().m_own.m_enabled) return false;
    return *number ? label->m_own.m_enabled && label->m_text == std::u16string(number, number + std::strlen(number)) : !label->m_own.m_enabled;
}
bool has_color_of_button() {
    const game::Color &ours = g_gift_button->sign()->m_own.m_color, &its = theirs().m_own.m_color;
    return ours.r == its.r && ours.g == its.g && ours.b == its.b && ours.a == its.a;
}
MessageWindow& window() { return static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->m_message; }

Vector3 he_was{0, 0, 0};
float his_life = 0, time_then = 0;
bool fight_waits() { return ridley_now().at().x == he_was.x && ridley_now().at().y == he_was.y && g_game->m_time_played == time_then; }

const Part kParts[] = {
    {"no message", 60, [](uint32_t since) {
        const StringId unlocked("AMIIBO_MENU_UNLOCKED"), game("GAME");
        if (since == 0) g_game->m_board.set(game.hash(), unlocked, true), lock_panels({.lower = true}), let_abilities_unlock(false), window().tell(MessageWindow::Kind::kAmiibo);
        if (since < 10) return false;
        check(!window().m_is_open && !g_game->is_paused() && !panels_are_locked() && !menu().m_abilities_dont_unlock, "with none the first larva's message about amiibo doesn't come, and all is as after its answer");
        return true;
    }},
    {"without any", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right"})) return false;
        check(!second_is_chosen() && !page().is_open(), "the menu's second button is passed over, though the level's script unlocked it");
        check(has_their_sign(), "and has the original's sign, dark");
        save_both("button_nothing");
        g_game->m_board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), false);
        g_gift_bags->set(GiftSetting::kPlay);
        return true;
    }},
    {"the message", 300, [](uint32_t since) {
        if (since == 0) press("b", true);
        if (since == 4) press("b", false);
        if (since == 40) check(plays_on(), "back in play"), window().tell(MessageWindow::Kind::kAmiibo);
        if (since == 80) check(window().m_is_open && window().m_kind == MessageWindow::Kind::kAmiibo && g_game->is_paused(), "while bags are won it comes"), save_both("message"), press("a", true);
        if (since == 84) press("a", false);
        if (since < 120) return false;
        check(!window().m_is_open && !g_game->is_paused(), "and A closes it");
        return true;
    }},
    {"none yet", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right"})) return false;
        check(!second_is_chosen(), "before the first bag the button is passed over, too");
        check(has_our_sign("") && !g_gift_button->is_pulsing(), "but its sign is a bag");
        save_both("button_none");
        return true;
    }},
    {"as amiibo's is unlocked", 300, [](uint32_t since) {
        if (since == 0) g_game->m_board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), true);
        if (!presses(since, {"b", "start", "right", "a"})) return false;
        check(second_is_chosen() && is_listed({}, 0, "back"), "once the level's script has unlocked it the page says that there is none");
        save_both("none");
        return true;
    }},
    {"no way on", 300, [](uint32_t since) {
        if (!presses(since, {"a", "down", "up", "b"})) return false;
        check(!page().is_open() && is_in(CIngameMenu::kPause) && second_is_chosen(), "A and the D-pad do nothing there, and B leads back to the menu");
        g_game->m_board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), false);
        return true;
    }},
    {"back to play", 300, [](uint32_t since) { return presses(since, {"b"}) && plays_on(); }},
    {"ten hours", 300, [](uint32_t since) {
        if (since == 0) g_game->m_time_played = 20 * 1800;
        if (since < 5) return false;
        check(g_gift_bags->book().given == 20, "twenty bags come");
        puts_bags(kAll);
        g_game->keep(String("before him"), String("[MANTAIN]"), {});
        return true;
    }},
    {"goes in", 400, [](uint32_t) { return press(std::vector{kRight}), g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { return press(kNone), !g_cutscenes.plays(); }},
    {"the fight", 400, [](uint32_t since) {
        const Ridley it = ridley_now();
        if (since == 0) keeps_her_well();
        if (since < 100 || plays(*it.own) == "airrelax" || !dynamic_cast<const IngameMode&>(*g_game->m_mode).can_open_menu()) return false;
        tells("as he strikes");
        uses_up();
        he_was = it.at(), his_life = it.life->life();
        return true;
    }},
    {"START in it", 300, [](uint32_t since) {
        if (!presses(since, {"start", "right"})) return false;
        check(has_our_sign("7") && g_gift_button->is_pulsing(), "the bag has a 7 beside it, and pulses");
        check(second_is_chosen() && !page().is_open(), "in the middle of the fight: with bags the second button can be chosen, though nothing unlocked it");
        he_was = ridley_now().at(), time_then = g_game->m_time_played;
        return true;
    }},
    {"the pulse", 300, [](uint32_t since) {
        static float least = 1, most = 0;
        const float now = g_gift_button->pulse();
        if (since == 0) press("left", true);
        if (since == 4) press("left", false);
        if (since < 30) return false;
        if (now == 1) save_both("button_several_new");
        if (now == 0) check(has_color_of_button(), "at its lowest it has the button's own color");
        least = std::min(least, now), most = std::max(most, now);
        if (since < 100) return false;
        check(!second_is_chosen() && least == 0 && most == 1, "it goes from one color to the other and back in two seconds, also while another button is chosen");
        return true;
    }},
    {"there again", 300, [](uint32_t since) { return presses(since, {"right"}) && second_is_chosen(); }},
    {"the page", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(is_listed(kListed, 0, "use"), "A: the page lists what there is, and the first can be used");
        check(g_gift_bags->book().looked_at[size_t(Gift::kAeion)] && g_gift_bags->book().looked_at[size_t(Gift::kFusionMode)], "and all of it was looked at now");
        check(are_held(kAll) && energy() == 40, "but nothing is used by that");
        save_both("all");
        return true;
    }},
    {"energy", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(energy() == kMost && are_held({{Gift::kEnergy, 1}, {Gift::kMissiles, 1}, {Gift::kSuperMissiles, 1}, {Gift::kPowerBombs, 1}, {Gift::kAeion, 1}, {Gift::kFusionMode, 1}}), "A once more: all her energy is there, and one bag less");
        check(missiles() == 3 && bombs() == 1 && aeion() == 100, "and nothing else");
        check(is_listed(kListed, 0, "full"), "the other one can't be used now");
        save_both("full");
        return true;
    }},
    {"it is full", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(g_gift_bags->book().of(Gift::kEnergy) == 1 && page().is_open(), "A: it stays there");
        return true;
    }},
    {"missiles", 300, [](uint32_t since) {
        if (!presses(since, {"down", "a"})) return false;
        check(missiles() == 200 && bombs() == 1 && aeion() == 100 && g_gift_bags->book().of(Gift::kMissiles) == 0, "down, A: her missiles, and nothing else");
        check(is_listed({Gift::kEnergy, Gift::kSuperMissiles, Gift::kPowerBombs, Gift::kAeion, Gift::kFusionMode}, 1, "not_now"), "their line goes, and the next is chosen: Super Missiles, which she hasn't");
        return true;
    }},
    {"what she hasn't", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(g_gift_bags->book().of(Gift::kSuperMissiles) == 1 && has("ITEM_WEAPON_SUPER_MISSILE_CURRENT") <= 0, "A: nothing comes of it, and the bag stays");
        save_both("not_now");
        return true;
    }},
    {"the menu beneath", 300, [](uint32_t since) {
        if (!presses(since, {"right", "r", "l", "start"})) return false;
        check(page().is_open() && is_in(CIngameMenu::kPause) && second_is_chosen(), "the menu under the page hears nothing meanwhile");
        return true;
    }},
    {"by keys", 300, [](uint32_t since) {
        if (!presses(since, {"key S", "key L"})) return false;
        check(bombs() == 5 && aeion() == 100 && is_listed({Gift::kEnergy, Gift::kSuperMissiles, Gift::kAeion, Gift::kFusionMode}, 2, "use"), "S and L: her power bombs");
        return true;
    }},
    {"by the arrows and the stick", 300, [](uint32_t since) {
        if (!presses(since, {"key Down", "key Down", "stick down", "key Up", "stick up"})) return false;
        check(page().chosen() == 3, "the arrows and the stick go along the lines, and around");
        return true;
    }},
    {"aeion", 300, [](uint32_t since) {
        if (!presses(since, {"up", "a"})) return false;
        check(aeion() == aeion_of_player()->most() && aeion() > 100 && is_listed({Gift::kEnergy, Gift::kSuperMissiles, Gift::kFusionMode}, 2, "later"), "her Aeion");
        return true;
    }},
    {"what can't be opened yet", 300, [](uint32_t since) {
        if (!presses(since, {"a"})) return false;
        check(are_held({{Gift::kEnergy, 1}, {Gift::kSuperMissiles, 1}, {Gift::kFusionMode, 1}}), "a permanent one stays");
        check(fight_waits(), "the fight has waited all the while");
        save_both("later");
        return true;
    }},
    {"on with it", 300, [](uint32_t since) {
        if (!presses(since, {"b"})) return false;
        check(!page().is_open() && is_in(CIngameMenu::kPause) && second_is_chosen(), "B: the menu, with the same button");
        check(has_our_sign("3") && !g_gift_button->is_pulsing() && has_color_of_button(), "three are left, and as all were looked at nothing pulses any more");
        save_both("button_seen");
        return true;
    }},
    {"the fight goes on", 300, [](uint32_t since) {
        if (!presses(since, {"b"}) || !plays_on() || since < 80) return false;
        check(!fight_waits() && ridley_now().life->life() == his_life && fight_camera() && energy() > 40, "B: the fight goes on, with him as he was, and she has what she was given");
        return true;
    }},
    {"Samus dies", 1500, [](uint32_t since) {
        press(kNone);
        if (since == 0) {
            life_of(her())->set_life(1, false);
            Hit hit;
            hit.m_damage = 100;
            life_of(her())->hit(hit);
        }
        if (menu().m_state == CIngameMenu::kAfterDeath && !menu().m_is_changing) {
            WidgetEvent yes;
            static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())->on_activated(yes);
        }
        static bool was_dead = false;
        was_dead |= life_of(her())->is_dead();
        if (since < 200 || !was_dead || life_of(her())->is_dead()) return false;
        check(are_held(kAll) && !g_gift_bags->book().looked_at[size_t(Gift::kEnergy)], "she tries again, and all that she had at the checkpoint is back");
        return true;
    }},
    {"it is used and saved", 1500, [](uint32_t since) {
        if (since < 60 || !plays_on() || g_game->m_scenario_is_loading) return false;
        life_of(her())->set_life(40, true);
        check(g_gift_bags->use(Gift::kEnergy) && energy() == life_of(her())->most(), "one more is used");
        g_game->save(String("test"), String("[MANTAIN]"), true, {});
        return true;
    }},
    {"the save", 1500, [](uint32_t since) {
        if (since == 60) puts_bags({}), check(!saving().is_going_on() && g_game->go_on_from_save(), "the save is read");
        if (since < 100 || !plays_on() || g_game->m_scenario_is_loading || g_game->m_request.m_asked) return false;
        check(g_gift_bags->book().of(Gift::kEnergy) == 1 && g_gift_bags->book().of(Gift::kMissiles) == 1, "and has one less of that kind");
        auto& items = *static_cast<CInventoryComponent*>(her().way(Way::kInventory));
        items.set(StringId("ITEM_WEAPON_SUPER_MISSILE_MAX"), 12), items.set(StringId("ITEM_WEAPON_SUPER_MISSILE_CURRENT"), 2), items.set(StringId("ITEM_WEAPON_MISSILE_CURRENT"), 3);
        puts_bags({{Gift::kSuperMissiles, 1}});
        return true;
    }},
    {"a single bag", 300, [](uint32_t since) {
        if (!presses(since, {"start"}) || g_gift_button->pulse() < 1) return false;
        check(has_our_sign("") && g_gift_button->is_pulsing(), "a single new bag has no number, and pulses");
        save_both("button_one_new");
        return true;
    }},
    {"super missiles", 300, [](uint32_t since) {
        if (!presses(since, {"right", "a", "a"})) return false;
        check(has("ITEM_WEAPON_SUPER_MISSILE_CURRENT") == 12 && missiles() == 3 && are_held({}), "she has Super Missiles now, and all of them come back, and nothing else");
        check(is_listed({}, 0, "back"), "the page is empty then");
        return true;
    }},
    {"all used", 300, [](uint32_t since) {
        if (!presses(since, {"b"})) return false;
        check(second_is_chosen() && has_our_sign("") && !g_gift_button->is_pulsing(), "the button stays lit without any, and rests");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(6000, 45); }
