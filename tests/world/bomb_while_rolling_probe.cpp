// A press of fire while Samus's action doesn't let her, on the requests of tests/world/bomb_while_rolling.py, which has the original's side. stdin: a case to a line; stdout: a line for each of the
// two gun parts: whether it keeps a shot, and what its part "FIRE" was asked for.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/combat/guns.h"
#include "game/engine/blackboard.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fire_component.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"

extern "C" {
#include "lauxlib.h"
}

using namespace msr;
using namespace msr::game;

namespace {

struct Open : CGunComponent {
    using CGunComponent::mAC;
    using CGunComponent::shoot;
};

// One that can always fire.
struct Second : CMissileGun {
    bool can_fire() const override { return true; }
};

struct One {
    CEntity entity;
    Open gun;
    Second second;
    CFireComponent fires;
    CInventoryComponent items;
    CAnimationComponent plays;
    CAnimatedNode node;
    ActionGroup group{StringId("Default")};
    ActionSet set{StringId(""), 1, &group};
    Action action{0};

    One(const std::string& name, bool runs, bool cant, bool has_second, float owned) {
        const auto way = [this](Way which, CComponent& its) { entity.ways[static_cast<size_t>(which)] = &its, its.entity = &entity; };
        way(Way::kGun, gun), way(Way::kInventory, items), way(Way::kAnimation, plays);
        fires.entity = &entity;
        action.name = StringId(name.c_str());
        if (cant) {
            ActionCall& call = action.calls.emplace_back();
            call.name = StringId("Cant Fire"), call.whole = true, call.spans.emplace_back();
        }
        action.set = &set;
        node.m_runs = runs, node.m_playing.m28 = &action;
        plays.m_tree = new AnimationTree(AnimationTreeFile{StringId("made up")});   // the part deletes it
        plays.m_tree->m_animated.push_back(&node);
        items.set(StringId("item"), owned);
        MemoryStream beam;
        const auto put = [&beam](const char* text) { beam.write(text, static_cast<uint32_t>(std::strlen(text) + 1)); };
        for (const char* const each : {"beam", "CPowerBeamGun", "third"}) put(each);
        beam.write("\0\0\0", 4);
        for (const char* const each : {"", "burst", "charge", "", "", "sound"}) put(each);
        beam.write("\0\0\0\0\0\0\0", 8), beam.move_to(0);
        gun.add_primary_gun(beam);
        gun.m_gun = dynamic_cast<CPrimaryGun*>(gun.gun_of(StringId("beam")));
        if (!has_second) return;
        second.m_name = StringId("missile"), second.m_item = StringId("item"), second.m_entity = &entity;
        gun.m_second = &second;
    }

    void say(const char* who) const {
        std::printf("%s %d %s %d %d %d %d\n", who, gun.mAC, fires.m_gun ? fires.m_gun->m_name.c_str() : "-", fires.m_second, fires.m_gun ? fires.m_how.m_kind : 0, fires.m_how.m_charged, fires.m_how.m5);
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        bool first, cant, runs, balls_cant, second, owned, waits, kept;
        int there = 0;
        std::string action, balls_action;
        words >> first >> cant >> action >> runs >> balls_cant >> balls_action >> there >> second >> owned >> waits >> kept;
        One her(action == "-" ? "" : action, runs, cant, true, 1), ball(balls_action, true, balls_cant, second, owned);
        her.gun.m_fire = &her.fires;
        if (there & 2) ball.gun.m_fire = &ball.fires;
        if (!(there & 1)) ball.entity.ways[static_cast<size_t>(Way::kGun)] = nullptr;
        game_entities().m_first_player = EntityHandle(&her.entity);
        game_entities().m_second_player = EntityHandle(there & 4 ? &ball.entity : nullptr);
        her.gun.mAC = ball.gun.mAC = kept;
        if (waits) ball.fires.m_gun = ball.gun.m_gun;
        her.gun.shoot(first);
        her.say("hers"), ball.say("ball's");
        std::fflush(stdout);
        game_entities().m_first_player = game_entities().m_second_player = EntityHandle();
    }
}
