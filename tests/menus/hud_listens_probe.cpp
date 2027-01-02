// Whom the HUD listens to, on the requests of tests/menus/hud_listens.py, which has the original's side. stdin: a request to a line, its parts separated by tabs; stdout: the lists of the game, and a
// line with a dot.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "crt/arm_float.h"
#define private public                               // the three lists of each, and what the HUD comes into them with
#include "game/engine/listeners.h"
#include "game/menus/hud.h"
#undef private
#include "game/engine/game_object.h"

using namespace msr;
using namespace msr::game;

namespace {

CHUD* g_hud = nullptr;
std::map<const void*, std::string> g_who;

// `to` is called with each of the seven: its name, the game's list and what the HUD has for it.
template <class Do> void each(Do&& to) {
    to("items", g_game->m_item_listeners, &CHUD::m_hears_items);
    to("second gun", g_game->m_second_gun_listeners, &CHUD::m_hears_second_gun);
    to("gun", g_game->m_gun_listeners, &CHUD::m_hears_gun);
    to("burst", g_game->m_burst_listeners, &CHUD::m_hears_burst);
    to("hit", g_game->m_hit_listeners, &CHUD::m_hears_hit);
    to("life", g_game->m_life_listeners, &CHUD::m_hears_life);
    to("aeion", g_game->m_aeion_listeners, &CHUD::m_hears_aeion);
}

void show() {
    each([](const char* name, auto& its, auto) {
        std::printf("%s: ", name);
        const char* between = "";
        for (const auto* const list : {&its.m_all, &its.m_come, &its.m_go}) {
            std::printf("%s", std::exchange(between, " | "));
            for (size_t i = 0; i < list->size(); ++i) std::printf("%s%s", i ? ", " : "", g_who[(*list)[i]].c_str());
        }
        std::puts("");
    });
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, which, other, name;
        std::getline(words, what, '\t'), std::getline(words, which, '\t'), std::getline(words, other, '\t'), std::getline(words, name, '\t');
        if (what == "new") {
            uint32_t telling = std::strtoul(which.c_str(), nullptr, 10);
            each([&](const char*, auto& its, auto) { its.m_all.clear(), its.m_come.clear(), its.m_go.clear(), its.m_tells = std::exchange(telling, telling >> 1) & 1; });
            g_who.clear();
            g_hud = new CHUD;
            each([&](const char*, auto&, auto own) { g_who[&(g_hud->*own)] = "the HUD"; });
        } else if (what == "start") {
            g_hud->on_start();
            each([](const char* name, auto&, auto own) { if ((g_hud->*own).m_who != g_hud || !(g_hud->*own).m_hears) std::printf("%s is heard by nobody\n", name); });
        } else if (what == "go") {
            delete std::exchange(g_hud, nullptr);
        } else {
            each([&](const char* its_name, auto& its, auto own) {
                if (which != its_name) return;
                if (what == "telling") return void(its.m_tells = other == "1");
                auto* const one = new std::remove_reference_t<decltype(g_hud->*own)>;   // outlives all lists
                g_who[one] = name;
                (other == "1" ? its.m_come : its.m_all).push_back(one);
            });
        }
        show();
        std::puts(".");
        std::fflush(stdout);
    }
}
