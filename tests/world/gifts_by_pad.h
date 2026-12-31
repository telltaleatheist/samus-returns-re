// Ridley's test level gone through by a made-up gamepad and by keys: what the tests of the gift bags share.
#pragma once
#include "ridley_in_play.h"
#include "both_screens.h"
#include "made_up_pad.h"

#include "game/menus/ingame_menu.h"
#include "upgrades/gift_bags.h"
#include "upgrades/gift_page.h"

namespace {

using Bags = std::vector<std::pair<Gift, int>>;

const CIngameMenu& menu() { return *static_cast<const CIngameMenu*>(g_game->m_menu_of_play.get()); }
const GiftPage& page() { return *g_gift_page; }
bool is_in(int32_t state) { return menu().m_state == state && !menu().m_is_changing; }
bool plays_on() { return is_in(CIngameMenu::kPlay) && g_game->m_mode->m_name == "INGAME"; }
[[maybe_unused]] bool second_is_chosen() { return menu().m_chosen == &menu().m_pause_buttons[CIngameMenu::kPauseAmiibo]; }

bool are_held(const Bags& wanted) {
    std::array<int, kGifts> all{};
    for (const auto& [gift, number] : wanted) all[size_t(gift)] = number;
    return g_gift_bags->book().held == all;
}
bool is_listed(const std::vector<Gift>& wanted, size_t chosen, const char* says) { return page().is_open() && page().kinds() == wanted && page().chosen() == chosen && page().says() == says; }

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

void puts_bags(const Bags& bags) {
    GiftBook book = g_gift_bags->book();
    book.held = {}, book.looked_at = {};
    for (const auto& [gift, number] : bags) book.of(gift) = number;
    write_gifts(g_game->m_board, book);
}

}  // namespace
