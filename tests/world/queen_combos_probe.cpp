// In which order the Metroid Queen attacks, by the combos of her script, on the requests of tests/world/queen_combos.py, which has the original's side. stdin: a command to a line, its parts separated by tabs, a file in hex; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/script/report.h"
#include "game/script/script_host.h"
#include "game/world/ai_attack_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/queen_ai.h"
#include "game/world/script_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
uint32_t number(const std::string& text) { return uint32_t(std::stoul(text, nullptr, 16)); }

std::vector<int32_t> drawn;                          // random numbers, the next one last

// The Queen with what of her is asked for, and Samus with her Power Bombs.
struct Fight {
    Fight() {
        named.name = StringId("QUEEN");
        entity.actor_class = &named;
        script.m_name = String("Queen");
        settings.set_defaults();
        ai.take_settings(&settings, false);
        script.entity = ai.entity = attacks.entity = &entity;
        entity.ways[size_t(Way::kScript)] = &script;
        entity.ways[size_t(Way::kAI)] = &ai;
        entity.ways[size_t(Way::kAIAttack)] = &attacks;
        inventory.entity = &samus;
        samus.ways[size_t(Way::kInventory)] = &inventory;
        samus.on = true, samus.waits_for_group = false;
        game_entities().m_player = EntityHandle(&samus);
    }
    ~Fight() { game_entities().m_player = {}; }

    int32_t of(const CAttack* attack) const {
        for (size_t i = 0; i < ai.m_attacks.size(); ++i)
            if (ai.m_attacks.begin()[i] == attack) return int32_t(i);
        return -1;
    }
    void tree(const CQueenComboAttack& one, int depth) const {
        std::printf("%*s%d %x %x %x %x %d %d", depth, "", of(one.m_attack), bits(one.m_chance), bits(one.m_seconds), bits(one.m_least_pause), bits(one.m_most_pause), one.m_abort_when_hit, one.m_needs_power_bomb);
        for (const StringId& each : one.m_forbidden) std::printf(" '%s'", each.c_str());
        std::printf(" of %s after %d\n", one.m_combo ? one.m_combo->m_name.c_str() : "none", one.m_after ? of(one.m_after->m_attack) : -2);
        for (const CQueenComboAttack* const each : one.m_next) tree(*each, depth + 1);
    }
    void trees() const {
        for (const auto& stage : ai.m_combos.m_of_stage) {
            std::printf("stage %zu\n", stage.size());
            for (const auto& each : stage) {
                std::printf("combo %s %x %d %d", each->m_name.c_str(), bits(each->m_chance), each->m_needs_power_bomb, each->m_can_repeat);
                for (const StringId& name : each->m_forbidden) std::printf(" '%s'", name.c_str());
                std::puts("");
                if (each->m_first) tree(*each->m_first, 1);
            }
        }
    }
    void one(const char* what, const CQueenComboAttack* attack) const { std::printf(" %s %s %d", what, attack && attack->m_combo ? attack->m_combo->m_name.c_str() : "none", attack ? of(attack->m_attack) : -2); }
    void tells(const List<CAttack*>& may) const {
        const QueenCombos& its = ai.m_combos;
        std::printf("is %s", its.m_combo ? its.m_combo->m_name.c_str() : "none");
        one("at", its.m_attack), one("last", its.m_last);
        std::printf(" %d %d %x '%s' %x left %zu may", its.m_aborts, its.m_samus_was_hit, bits(its.m_since_hit), its.m_wanted.c_str(), bits(ai.m1A4), drawn.size());
        for (const CAttack* const each : may) std::printf(" %d", of(each));
        std::puts("");
    }

    CCharClass named;
    CEntity entity, samus;
    CScriptComponent script;
    CCharClassQueenAIComponent settings;
    CQueenAIComponent ai;
    CAIAttackComponent attacks;
    CInventoryComponent inventory;
};

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

int main() {
    build_classes();
    crt::set_game_float_mode();
    script::on_report = [](const script::Report& report) {
        if (!report.detail.empty()) std::printf("report %s\n", report.detail.c_str());
    };
    std::map<std::string, std::string> files;
    std::unique_ptr<script::ScriptHost> host;
    std::unique_ptr<GameObject> game;
    std::unique_ptr<Fight> fight;
    const auto stop = [&] {
        if (fight) fight->entity.ways = {}, fight->samus.ways = {};
        fight.reset(), host.reset();
        if (lua::g_state) lua_close(lua::g_state);
        lua::g_state = nullptr;
    };
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> part;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) part.push_back(word);
        const std::string& what = part[0];
        List<CAttack*> may;
        if (what == "new") {
            stop();
            files.clear();
            lua::g_state = lua::new_state();
            lua::open_libraries(lua::g_state);
            script::add_game_to_scripts(lua::g_state);
            host = std::make_unique<script::ScriptHost>([&](const std::string& path, std::string* data) {
                const auto found = files.find(path);
                return found != files.end() && (*data = found->second, true);
            });
            script::g_script_host = host.get();
            game = std::make_unique<GameObject>();
            g_game = game.get();
            fight = std::make_unique<Fight>();
        } else if (what == "file") {
            std::string& data = files[part[1]];
            for (size_t i = 0; i + 1 < part[2].size(); i += 2) data += char(number(part[2].substr(i, 2)));
        } else if (what == "load") {
            std::printf("load %d\n", host->load(part[1], part[2], true));
        } else if (what == "tree") {
            fight->ai.pre_begin_play();
            fight->trees();
        } else {
            CQueenAIComponent& ai = fight->ai;
            drawn.clear();
            for (size_t i = part.size(); i-- > 1 && part[i][0] == 'r';) drawn.push_back(int32_t(number(part[i].substr(1))));
            if (what == "choose") {
                ai.m_preset = int32_t(number(part[1]));
                fight->inventory.set(StringId("ITEM_WEAPON_POWER_BOMB_CURRENT"), std::bit_cast<float>(number(part[2])));
                AttackAsked asked;
                asked.m_own = &fight->entity;
                std::istringstream those(part[3]);
                for (int which; those >> which;) asked.m_may.append(ai.m_attacks[uint32_t(which)]);
                ai.order_attacks(asked, ai.m_preset, false);
                may = asked.m_may;
            } else if (what == "done") {
                ai.remember(*ai.m_attacks[number(part[1])]);
            } else if (what == "ended") {
                ai.attack_ended(nullptr);
            } else if (what == "let go") {
                ai.let_attack_go(part[1] == "1");
            } else if (what == "hit") {
                ai.m_combos.samus_was_hit();
            } else if (what == "step") {
                fight->attacks.m_attacks = part[2] == "1";
                ai.m1A4 = 1;
                ai.step(std::bit_cast<float>(number(part[1])));
                std::printf("camera %x\n", bits(ai.m_camera_ahead));
            } else if (what == "arcs") {
                ai.m_arcs.clear();
                if (part[1] == "1") ai.m_arcs.emplace_back();
            } else if (what == "wants") {
                ai.m_combos.m_wanted = StringId(part.size() > 1 ? part[1].c_str() : "");
            } else if (what == "renew") {
                ai.m_ahead = 1;
                ai.renew();
                std::printf("ahead %d\n", ai.m_ahead);
            } else if (what == "put away") {
                ai.put_away();
                fight->trees();
            }
            fight->tells(may);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    stop();
}
