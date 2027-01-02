// The part of Samus that has the Baby, on the requests of tests/world/baby_creation.py, which has the original's side. The source of the game is compiled into this program with her items, the Baby's model and mind and the making of an
// entity stood in for. stdin: a request to a line; stdout: what was called, what is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"
#include "game/world/baby_ai.h"
#include "game/world/baby_creation.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario_entities.h"

namespace msr::game {
namespace {

struct ShimItems : CComponent {
    float amount(const StringId& item) const { return item.hash() == StringId("ITEM_BABY_HATCHLING").hash() ? has : -1; }
    void set(const StringId& item, float amount) { std::printf("gives%s %x\n", item.hash() == StringId("ITEM_BABY_HATCHLING").hash() ? "" : " another", std::bit_cast<uint32_t>(has = amount)); }
    float has = 0;
};
struct ShimObject { bool m_left_out = false; };
struct ShimHeld { ShimObject m_object; };
struct ShimModel : CComponent { ShimHeld* m_held = nullptr; };
struct ShimAI : CComponent { bool m_to_goal = false; };
ShimAI* shim_baby_ai_of(const CEntity* of) { return static_cast<ShimAI*>(of->way(Way::kAI)); }
CEntity* g_makes;
CEntity* shim_make_entity(EntityLists&, const char* name, CCharClass*, uint8_t flags) { return std::printf("makes %s %x\n", name, flags), g_makes; }

}  // namespace
}  // namespace msr::game

#define CInventoryComponent ShimItems
#define CModelUpdaterComponent ShimModel
#define CBabyHatchlingAIComponent ShimAI
#define baby_ai_of shim_baby_ai_of
#define make_entity shim_make_entity
#include "../../src/game/world/baby_creation.cpp"
#undef CInventoryComponent
#undef CModelUpdaterComponent
#undef CBabyHatchlingAIComponent
#undef baby_ai_of
#undef make_entity

using namespace msr;
using namespace msr::game;

namespace {

struct Hers {
    Hers() : level(game_entities()) {
        part.entity = &her;
        model.m_held = &held;
        baby.ways[size_t(Way::kModelUpdater)] = &model, baby.ways[size_t(Way::kAI)] = &ai;
        her.ways[size_t(Way::kInventory)] = &items;
        baby.on = true;
        game_entities().m_player = EntityHandle(&her);
    }
    ~Hers() {
        game_entities().m_player = {}, part.m_baby = {};
        for (CEntity* const each : {&her, &baby}) each->group = nullptr, each->ways.fill(nullptr);
        level.m_inside.clear();
    }
    ScenarioEntities level;
    CEntity her, baby;
    ShimItems items;
    ShimModel model;
    ShimHeld held;
    ShimAI ai;
    CBabyHatchlingCreationComponent part;
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<Hers> at;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] {
            uint32_t its;
            words >> std::hex >> its;
            return its;
        };
        if (what == "new") at.reset(), at = std::make_unique<Hers>();
        else if (what == "make") {
            g_makes = number() ? &at->baby : nullptr;
            at->part.pre_begin_play();
            std::printf("made %d\n", at->part.m_baby.get() == &at->baby);
        } else if (what == "is") {
            game_entities().m_player = number() ? EntityHandle(&at->her) : EntityHandle();
            at->her.ways[size_t(Way::kInventory)] = number() ? &at->items : nullptr;
            at->items.has = std::bit_cast<float>(number());
            at->her.group = number() ? &at->level : nullptr;
            at->baby.on = number(), at->baby.waits_for_group = number();
            at->level.m_inside.clear(), at->baby.group = number() ? &at->level : nullptr;
            at->held.m_object.m_left_out = number(), at->ai.m_to_goal = number();
        } else std::printf("answers %d\n", what == "show" ? at->part.show_if_hers() : at->part.spawn());
        std::printf("baby on %d in %d left out %d to its goal %d\n.\n", at->baby.on, at->baby.group != nullptr, at->held.m_object.m_left_out, at->ai.m_to_goal);
        std::fflush(stdout);
    }
}
