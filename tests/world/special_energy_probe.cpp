// Samus's Aeion on the requests of tests/world/special_energy.py, which has the original's side. stdin: a command to a line; stdout: what happened, the part, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/special_energy_component.h"
#include "tanks_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

// What she has is told in the order in which it is set, by the listeners of items: only those of who plays are.
struct World {
    CEntity entity, other;
    CCharClassComponent settings;
    CInventoryComponent items, other_items;
    CSpecialEnergyComponent part;
    World() {
        part.entity = &entity, part.settings = &settings;
        items.entity = &entity, other_items.entity = &other;
    }
    ~World() { entity.ways.fill(nullptr), other.ways.fill(nullptr), game_entities().m_player = {}; }
};
std::unique_ptr<World> world;

const StringId& most_id() { static const StringId kIt("ITEM_MAX_SPECIAL_ENERGY"); return kIt; }

void listen() {
    static int32_t who[2] = {1, 2};
    static Listeners<>::Listener hears[2];
    for (int i = 0; i < 2; ++i) {
        hears[i] = {&who[i], [](void* its) { return std::printf("hears %d\n", *static_cast<int32_t*>(its)) > 0; }};
        g_game->m_aeion_listeners.add(hears[i]);
    }
    static const Listeners<const ItemChange&>::Listener sets{nullptr, [](void*, const ItemChange& its) {
        const bool hers = game_entities().m_player.get() == &world->entity;
        return std::printf("sets %s %s %x\n", hers ? "hers" : "the other's", its.item == most_id().hash() ? "most" : "amount", bits(its.amount)) > 0;
    }};
    g_game->m_item_listeners.add(sets);
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    listen();
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") world = std::make_unique<World>(), take_tanks(0, 0, 0, 0, 0);
        CSpecialEnergyComponent& part = world->part;
        int answers = -1;
        if (what == "around") {
            const uint32_t who = next(), items = next();
            const float most = real(), amount = real();
            for (auto [items_of, whose] : {std::pair{&world->items, &world->entity}, std::pair{&world->other_items, &world->other}}) {
                items_of->~CInventoryComponent(), new (items_of) CInventoryComponent;
                items_of->entity = whose;
            }
            game_entities().m_player = {};
            if (items & 4) world->items.set(most_id(), most);
            if (items & 8) world->items.set(StringId("ITEM_CURRENT_SPECIAL_ENERGY"), amount);
            world->entity.ways[size_t(Way::kInventory)] = items & 1 ? &world->items : nullptr;
            world->other.ways[size_t(Way::kInventory)] = items & 2 ? &world->other_items : nullptr;
            game_entities().m_player = who == 0 ? EntityHandle() : EntityHandle(who == 1 ? &world->entity : &world->other);
        } else if (what == "has") part.m_most = real(), part.m_amount = real(), part.m_locked = next();
        else if (what == "tanks") {
            const uint32_t those = next();
            const float life = real(), energy = real(), missiles = real(), supers = real();
            take_tanks(those, life, energy, missiles, supers);
        } else if (what == "begin") part.pre_begin_play();
        else if (what == "renew") part.renew();
        else if (what == "reset") part.player_is_reset(g_game->m_board);
        else if (what == "set") part.set_amount(real());
        else if (what == "add") part.add(real());
        else if (what == "use") answers = part.use(real());
        else if (what == "most") part.set_most(real());
        else if (what == "fill") answers = part.fill();
        std::printf("has %x %x locked %d", bits(part.m_most), bits(part.m_amount), part.m_locked);
        if (answers >= 0) std::printf(" answers %d", answers);
        std::printf("\nitems");
        for (const CInventoryComponent* const its : {&world->items, &world->other_items})
            for (const StringId& each : {most_id(), StringId("ITEM_CURRENT_SPECIAL_ENERGY")}) std::printf(" %x", bits(its->amount(each)));
        std::puts("");
        say_tanks();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
