// What the Diggernaut attacks with, on the requests of tests/world/diggernaut_drills.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/diggernaut_drills.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "made_up_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    bool ends() { return (line >> std::ws).eof(); }
    std::string text() { std::string its; return line >> its, its == "-" ? "" : its; }
};

bool starts = true;
struct Part : CManicMinerBotAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool, int32_t) override { return std::printf("attacks %s %x %x\n", action.c_str(), bits(seconds), flags), starts; }
    void end_attack() override { std::puts("ends"); }
};

uint32_t may = 0;                                    // which of the nine may attack
template <class T>
struct Asked : T {
    bool may_be_chosen(const AttackAsked&, int32_t) const override { return may >> m_number & 1; }
    uint32_t m_number = 0;
};

constexpr uint32_t kFixed = 3, kAll = 9;             // those of its drills, and all
struct Creature {
    CCharClassManicMinerBotAIComponent settings;
    CManicMinerBotAIComponent ai;
    Part attacks;
    Asked<CAttack> rest[kAll - kFixed];           // of its lasers, the vortex and the rocks only the settings are asked for here
    Asked<CManicMinerBotWhippingDrillsAttack> whips;
    Asked<CManicMinerBotRotatingDrillsAttack> turns;
    Asked<CManicMinerBotCrushingDrillsAttack> strikes;
    // In the order of the original's list.
    CAttack* attack(uint32_t which) { return which == 0 ? static_cast<CAttack*>(&whips) : which == 1 ? static_cast<CAttack*>(&turns) : which == 2 ? static_cast<CAttack*>(&strikes) : &rest[which - kFixed]; }
};

std::vector<int32_t> drawn;                          // what comes next of random numbers, the next one last
size_t given = 0;
void takes_random(Words& words) {
    drawn.clear();
    while (!words.ends()) drawn.insert(drawn.begin(), int32_t(words.next()));
    given = drawn.size();
}

void show(const CCharClassAttack& its) {
    std::printf("'%s' '%s' %d %d %d %d", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target);
    for (const float each : {its.m_on_screen_for, its.m_after_begin, std::bit_cast<float>(its.m_target_is), its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height,
                             its.m_least_distance, its.m_most_distance, its.m_after_hold})
        std::printf(" %x", bits(each));
    std::puts("");
    for (const CAttackPreset* const each : its.m_presets) {
        const auto& one = dynamic_cast<const CAttackPreset_Default&>(*each);
        std::printf("preset");
        for (const float value : {one.m_least_pause, one.m_most_pause, one.m_again_after, one.m_abuse_time, one.m_near, one.m_medium, one.m_far, one.m_abused_near, one.m_abused_medium, one.m_abused_far,
                                  std::bit_cast<float>(one.m_player_is), one.m_at_end_for, one.m_at_end_less_than})
            std::printf(" %x", bits(value));
        std::printf(" %d %d %d %d\n", one.m_enabled, one.m_looks_to_target, one.m_looks_away, one.m_minds_distance);
    }
}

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
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity& entity = *new CEntity;                  // these stay to the end
    auto* const player = new CEntity;
    MadeUpActions& actions = *new MadeUpActions(entity, {"relax", "attackrockthrowing", "attackrotatingdrills", "attackrotatingdrillsend", "attackwhippingdrillsl2r", "attackwhippingdrillsl2rend", "attackwhippingdrillsl2rturn", "attackwhippingdrillsr2l", "attackwhippingdrillsr2lend",
                                   "attackwhippingdrillsr2lturn"});
    CAnimationComponent& animation = actions.m_part;
    entity.on = player->on = true, entity.waits_for_group = false;
    Creature* now = nullptr;
    const auto tells = [&] { std::printf("is %d %d %x %x %d\n", now->ai.m_has_whipped, now->ai.m_has_turned_drills, now->ai.m_attacks_before_open, now->ai.m_attacks_begun, now->whips.m_done); };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            entity.ways = {};
            now = new Creature;
            entity.ways[size_t(Way::kAI)] = &now->ai, entity.ways[size_t(Way::kAnimation)] = &animation;
            for (const Way each : {Way::kAttack, Way::kAIAttack}) entity.ways[size_t(each)] = &now->attacks;
            now->attacks.entity = &entity;
        } else if (what == "attacks") {
            CCharClassManicMinerBotAIComponent& its = now->settings;
            its.set_defaults();
            its.m_short_distance = 300, its.m_long_distance = 600, its.m_drill_wave_after = words.real(), its.m_laser_rounds_1 = int32_t(words.next()), its.m_laser_rounds_2 = int32_t(words.next());
            for (int32_t* const each : {&its.m_least_attacks_1, &its.m_most_attacks_1, &its.m_least_attacks_2, &its.m_most_attacks_2, &its.m_least_attacks_3, &its.m_most_attacks_3}) *each = int32_t(words.next());
            for (float* const each : {&its.m_vortex_bomb_speed, &its.m_rock_speed, &its.m_rock_apart, &its.m_rock_wave_every, &its.m_rock_laser_speed, &its.m_rock_laser_prepares, &its.m_rock_laser_hurts}) *each = words.real();
            its.after_reading();
            now->ai.take_settings(&its, false), now->ai.entity = &entity;
            // The same ones, that are asked by the test whether they may.
            const std::vector<CAttack*> ported(now->ai.m_attacks.begin(), now->ai.m_attacks.end());
            now->ai.m_attacks.clear();
            now->whips.m_number = 0, now->turns.m_number = 1, now->strikes.m_number = 2;
            for (uint32_t i = 0; i < kAll; ++i) {
                CAttack& one = *now->attack(i);
                if (i >= kFixed) now->rest[i - kFixed].m_number = i;
                one.take_settings(ported[i]->m_its);
                one.m_entity = &entity;
                now->ai.m_attacks.append(&one);
                show(*one.m_its);
            }
            const auto& whips = its.m_whipping_drills;
            std::printf("%d %x", whips.m_times, bits(its.m_crushing_drills.m_wave_seconds));
            for (const StringId* const each : {&whips.m_from_left, &whips.m_to_right, &whips.m_ends_left, &whips.m_turns_right, &whips.m_from_right, &whips.m_to_left, &whips.m_ends_right, &whips.m_turns_left}) std::printf(" %s", each->c_str());
            std::puts("");
            for (const auto* const each : {&its.m_turning_laser_1, &its.m_turning_laser_2})
                std::printf("%s %s %s %s %d %d\n", each->m_turns.c_str(), each->m_ends.c_str(), each->m_from_whip_to_right.c_str(), each->m_from_whip_to_left.c_str(), each->m_times, each->m_way);
            std::printf("%s %x\n", its.m_piercing_lasers.m_ends.c_str(), bits(its.m_vortex.m_speed));
            for (const CCharClassManicMinerBotRockThrowingAttack* const each : {&its.m_rocks, &its.m_rocks_and_laser}) {
                for (const StringId* const one : {&each->m_throws, &each->m_ends, &each->m_begins_left, &each->m_throws_left, &each->m_ends_left, &each->m_begins_right, &each->m_throws_right, &each->m_ends_right, &each->m_aims_sound,
                                                  &each->m_prepares_sound, &each->m_shoots_sound})
                    std::printf("%s ", one->c_str());
                std::printf("%d %d %x %x %x %x %x %x\n", each->m_waves, each->m_has_laser, bits(each->m_wave_every), bits(each->m_apart), bits(each->m_speed), bits(each->m_laser_speed), bits(each->m_laser_prepares), bits(each->m_laser_hurts));
            }
        } else if (what == "stands") {
            game_entities().m_player = EntityHandle(words.next() ? player : nullptr);
            entity.place.put_at({words.real(), 0, 0}), player->place.put_at({words.real(), 0, 0});
            actions.now_plays(words.text());
        } else if (what == "action") {
            const CAttack& its = *now->attack(words.next());
            now->ai.m_lost_left = words.next(), now->ai.m_lost_right = words.next();
            std::printf("begins with %s\n", its.m_its->action(entity).c_str());
            now->ai.m_lost_left = now->ai.m_lost_right = false;
        } else if (what == "state") {
            CManicMinerBotAIComponent& ai = now->ai;
            ai.m_has_whipped = words.next(), ai.m_has_turned_drills = words.next();
            ai.m_attacks_before_open = int32_t(words.next()), ai.m_attacks_begun = int32_t(words.next()), ai.m_preset = int32_t(words.next());
        } else if (what == "begins") {
            auto& its = dynamic_cast<COmegaStrikes&>(*now->attack(words.next()));
            now->whips.m_done = int32_t(words.next());
            its.begins();
            if (its.m_listened.get()) std::puts("listens");
            tells();
            its.ends();
            if (!its.m_listened.get()) std::puts("no longer");
        } else if (what == "ended") {
            auto& its = dynamic_cast<COmegaStrikes&>(*now->attack(words.next()));
            Action ended(1);
            ended.name = StringId(words.text().c_str());
            now->whips.m_done = int32_t(words.next());
            starts = words.next(), may = words.next();
            takes_random(words);
            const bool stays = its.action_ended(ended);
            for (COmegaStrikes* const next : {static_cast<COmegaStrikes*>(&now->whips), static_cast<COmegaStrikes*>(&now->turns)})
                if (next->m_listened.get()) std::puts("listens"), next->ends();
            std::printf("stays %d drawn %zu\n", stays, given - drawn.size());
            tells();
        } else if (what == "strikes") {
            CTunableCharClassAttackComponent::s_tunable.manic_miner_bot_crushing_drills_sonic_wave = words.real();
            const ShockWave so = now->strikes.wave();
            for (int i = 0; i < 2; ++i)
                std::printf("wave '%s' '%s' %d %x %x %x %x %x %x %x\n", so.m_actor.c_str(), so.m_hit.m_damage_name.c_str(), so.m_on_floor, bits(so.m_hit.m_damage), so.m_side, bits(so.m_most), bits(so.m_wide), bits(so.m_tilt), bits(so.m_seconds), bits(so.m_stays));
        } else if (what == "struck") {
            const uint32_t shows = words.next();
            auto* its = shows ? new CEntity : nullptr;                       // it stays to the end
            now->strikes.m_shows = EntityHandle(its);
            if (shows == 1) delete std::exchange(its, nullptr);
            now->strikes.ends();
            if (its && its->is_going) std::puts("goes");
            std::printf("keeps %d\n", now->strikes.m_shows.get() != nullptr);
        } else if (what == "done") {
            g_game->m_game_time = words.real();
            now->ai.remember(*now->attack(words.next()));
        } else if (what == "order") {
            may = words.next();
            takes_random(words);
            AttackAsked asked;
            asked.m_own = &entity, asked.m_done = &now->ai.m_done;
            now->ai.choose_attack(asked, false);
            std::printf("order ");
            for (const CAttack* const each : asked.m_may)
                for (uint32_t i = 0; i < kAll; ++i)
                    if (each == now->attack(i)) std::printf("%u", i);
            std::printf(" drawn %zu\n", given - drawn.size());
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
