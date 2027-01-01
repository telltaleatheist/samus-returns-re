// Who of several creatures chooses its attack first, on the requests of tests/world/attack_turns.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a
// line with a dot.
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
#include "game/world/ai_attack_component.h"
#include "game/world/ai_component.h"
#include "game/world/ai_states.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/attack_turns.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr int kCount = 4, kAttacks = 2;
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Ai : CBehaviorTreeAIComponent {
    int which = 0;
    CAttack* pick = nullptr;
    bool find_attacks(AttackAsked& asked, int32_t) const override {
        std::printf("asks %d %x %x\n", which, bits(asked.m_far), bits(asked.m_near));
        if (pick) asked.m_may.append(pick);
        return pick;
    }
    void order_attacks(AttackAsked&, int32_t, bool by_distance) const override { std::printf("by %d\n", by_distance); }
};

struct Creature {
    CEntity entity;
    Ai ai;
    CCharClassBehaviorTreeAIComponent tree_settings;
    CCharClassAIComponent plain_settings;
    CAIAttackComponent part;
    CCharClassAttack settings[kAttacks];
    CAttack attacks[kAttacks];
    CAIIdleState idle;
    CAIBehaviorTreeState tree;
    AIStateMachine states;
};

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
};

}  // namespace

bool msr::game::action_has(const CEntity&, const char*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity hers;
    alignas(16) static char scenario[16];            // only whether an entity has one is asked
    Creature* all = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {                         // the ones before stay, so nobody is gone
            all = new Creature[kCount];
            attack_turns().m_members.clear();
            attack_turns().m_since = 0;
            for (int i = 0; i < kCount; ++i) {
                Creature& its = all[i];
                its.ai.which = i, its.ai.entity = its.part.entity = &its.entity;
                its.idle.belong_to(its.entity), its.tree.belong_to(its.entity);
                for (int k = 0; k < kAttacks; ++k) its.attacks[k].m_entity = &its.entity, its.attacks[k].take_settings(&its.settings[k]);
                its.settings[0].add_preset(std::make_unique<CAttackPreset_Default>());
            }
        } else if (what == "target") {
            hers.place.put_at(words.vector());
            game_entities().m_player = EntityHandle(&hers);
        } else if (what == "creature") {
            Creature& its = all[words.next()];
            const uint32_t how = words.next(), state = words.next();
            const auto bit = [how](int number) { return bool(how >> number & 1); };
            its.entity.ways[size_t(Way::kAI)] = &its.ai;
            its.entity.ways[size_t(Way::kAIAttack)] = bit(0) ? &its.part : nullptr;
            its.ai.is_enabled = bit(2), its.entity.on = bit(3), its.entity.waits_for_group = bit(4);
            its.entity.group = bit(5) ? reinterpret_cast<ScenarioEntities*>(scenario) : nullptr;
            its.tree_settings.m_chooses_ahead = bit(8), its.tree_settings.m_all_choose = bit(11);
            const auto follows = CCharClassAIComponent::Follows(words.next());
            for (CCharClassAIComponent* const each : {static_cast<CCharClassAIComponent*>(&its.tree_settings), &its.plain_settings})
                each->m_waits_for_turn = bit(6), each->m_uses_target_place = bit(7), each->m_follows = follows;
            its.ai.m_own = !bit(10) ? nullptr : bit(9) ? &its.tree_settings : &its.plain_settings;
            its.ai.m_states = state ? &its.states : nullptr;
            its.states.m_now = Handle<CAIBaseState>(state == 2 ? static_cast<CAIBaseState*>(&its.tree) : &its.idle);
            its.ai.m_preset = int32_t(words.next());
            const uint32_t chosen = words.next();
            its.ai.m_chosen = chosen ? &its.attacks[chosen - 1] : nullptr;
            its.part.m_attack = words.next() ? &its.attacks[0] : nullptr;
            its.part.m_attacks = words.next();
            its.ai.m1D4 = words.real(), its.ai.m1D8 = words.real();
            its.entity.place.put_at(words.vector());
        } else if (what == "picks") {
            for (int i = 0; i < kCount; ++i) {
                const uint32_t which = words.next();
                all[i].ai.pick = which ? &all[i].attacks[which - 1] : nullptr;
            }
        } else {
            if (what == "step") attack_turns().step(words.real());
            else if (what == "choose") attack_turns().choose();
            else if (Creature& its = all[words.next()]; what == "on") its.ai.turned_on();
            else if (what == "off") its.ai.turned_off();
            else if (what == "begin") its.ai.begin_play();
            else if (what == "tree") its.tree.begins(nullptr);
            else if (what == "gives") AttackTurns::give_up(its.entity);
            std::printf("members");
            for (const AttackTurns::Member& each : attack_turns().m_members)
                for (int i = 0; i < kCount; ++i)
                    if (each.m_own.get() == &all[i].entity) std::printf(" %d:%x:%d", i, bits(each.m_distance), each.m_has_turn);
            std::printf("%s\nchosen", attack_turns().m_members.empty() ? " -" : "");
            for (int i = 0; i < kCount; ++i) std::printf(" %d", all[i].ai.m_chosen ? int(all[i].ai.m_chosen - all[i].attacks) + 1 : 0);
            std::printf(" %x\n", bits(attack_turns().m_since));
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
