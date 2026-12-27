// Ours for boss_checkpoints.py, which has what is asked: where Samus comes back to before a boss and after it. Each request is answered with what is kept, and with what is so then.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/enemy_life.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Told : BossCheckpoints {
    void keep(const char* key, const String& start_point, const GameObject::Keeping& how) override {
        std::printf("keeps '%s' at '%s' %d %d %d from %u to %u\n", key, start_point.c_str(), how.same_too, how.all, how.writes, uint32_t(how.from), uint32_t(how.to));
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    Blackboard& aside = g_game->kept(GameObject::Kept::kFourth);
    const uint32_t kPlayer = StringId("PLAYER").hash();
    const StringId kStart("StartPoint");
    CEntity player;
    CEnemyLifeComponent life;
    life.entity = &player, player.ways[size_t(Way::kLife)] = &life;
    game_entities().m_player = EntityHandle(&player);
    Told its;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        const auto text = [&] {
            std::string one;
            words >> one;
            return one == "-" ? std::string() : one;
        };
        const std::string what = text();
        if (what == "new") {
            its.~Told(), new (&its) Told;
            new (&aside) Blackboard;
        } else if (what == "life") {
            uint32_t state = 0, left = 0;
            words >> std::hex >> state >> left;
            life.m_state = CLifeComponent::State(state), life.m_life = std::bit_cast<float>(left);
        } else if (what == "aside") {
            aside.set(kPlayer, kStart, String(text().c_str()));
        } else if (what == "near") {
            std::string all[5];
            for (std::string& each : all) each = text();
            its.near(all[0].c_str(), all[1].c_str(), all[2].c_str(), all[3].c_str(), all[4].c_str());
        } else if (what == "began") {
            its.fight_began(StringId(text().c_str()));
        } else if (what == "died") {
            its.boss_died();
        } else if (what == "arrived") {
            its.arrived(StringId(text().c_str()));
        }
        String start("");
        const bool any = aside.get(kPlayer, kStart, &start);
        std::printf("'%s' '%s' '%s' %d aside %s\n.\n", its.m_before.c_str(), its.m_after.c_str(), its.m_boss.c_str(), its.m_is_dead, any ? start.c_str() : "none");
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);
}
