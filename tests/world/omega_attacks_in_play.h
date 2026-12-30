// What the tests of the Omega Metroid's attacks in play share: how often each came and hit her, which actions it played, and Samus set before it once more.
#pragma once
#include "omega_in_play.h"

#include <map>
#include <set>

#include "game/world/ai_attack_component.h"
#include "game/world/attack_turns.h"

namespace {

constexpr float kEnergy = 5000, kFloor = 7650;     // where she stands

struct Came {
    int32_t often = 0, hit = 0;
};
std::map<std::string, Came> came;                    // by an attack's name, since the last part
std::map<std::string, int32_t> did;                  // and by action
std::vector<std::string> bites, after_tail;         // what it bit with, and what came after each first stroke with its tail

const CAttack* attacks_with(const Omega& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }

// What it does, each action once, and what that takes from her.
void look(uint32_t since) {
    const Omega it = omega();
    static std::string last;
    static float had = kEnergy;
    static const CAttack* attack = nullptr;
    static uint32_t begun = 0;
    static bool hit = false;
    if (energy() > had) had = energy();
    const CAttack* const now = attacks_with(it);
    if (now != attack) {
        if (now) ++came[now->name().c_str()].often, hit = false;
        attack = now;
    }
    if (now && energy() < had && !std::exchange(hit, true)) ++came[now->name().c_str()].hit;
    if (last != plays(*it.own) || energy() < had) {
        std::printf("  %u: %s at %.0f, she %s at %.0f, energy %.0f\n", since, plays(*it.own), double(it.at().x), plays(her()), double(here().x), double(energy()));
        if (last != plays(*it.own)) ++did[plays(*it.own)], begun = since;
    }
    if (last.starts_with("attackbiteinit") && last != plays(*it.own)) bites.push_back(last);
    if (last == "attacktail1" && last != plays(*it.own)) after_tail.push_back(plays(*it.own));
    if (now && (since - begun) % 6 == 0) save("omega_" + std::string(plays(*it.own)) + "_" + std::to_string(since) + "_" + std::to_string(since - begun));
    last = plays(*it.own), had = energy();
}

bool stands(const Omega& it) { return !attacks_with(it) && (is(plays(*it.own), "relax") || is(plays(*it.own), "walk") || is(plays(*it.own), "back")); }

// She is before it again, as far off as that, once it has nothing to do and she stands. When it is near an end of the arena, or she would be, both begin elsewhere.
void puts_before(const Omega& it, float far) {
    constexpr float kWall = 1750;
    if (!stands(it) || !is(plays(her()), "relax") || is_ignored()) return;
    const float way = it.own->place.angles().y > 0 ? 1.0f : -1.0f;
    float at = std::fabs(it.at().x - 300) > 800 ? 300.0f : it.at().x;
    if (way * at + far > kWall) at = way * (kWall - far);
    if (at != it.at().x) it.own->put_at({at, it.at().y, it.at().z});
    stands_at(her(), at + way * far, kFloor);
    if (energy() < kEnergy / 2) life_of(her())->set_life(kEnergy, false);
}

void begins() {
    came.clear(), did.clear(), bites.clear();
    life_of(her())->set_most(kEnergy), life_of(her())->set_life(kEnergy, false);
    press({});
}
// None of these attacks, in both ways to fight. It would wait for one that it had chosen before.
[[maybe_unused]] void without(const Omega& it, std::initializer_list<const CAttack*> attacks) {
    for (const CAttack* const each : attacks)
        for (CAttackPreset* const preset : each->m_its->m_presets) preset->m_enabled = false;
    if (std::ranges::find(attacks, it.ai->m_chosen) != attacks.end()) AttackTurns::give_up(*it.own);
}
[[maybe_unused]] void without_stalactites(const Omega& it) { without(it, {&it.ai->m_quake, &it.ai->m_pool}); }
[[maybe_unused]] void without_plasma(const Omega& it) { without(it, {&it.ai->m_stream, &it.ai->m_front, &it.ai->m_arc, &it.ai->m_quake, &it.ai->m_pool}); }
[[maybe_unused]] void tell() {
    for (const auto& [name, each] : came) std::printf("  %s: %d times, %d hit\n", name.c_str(), each.often, each.hit);
}

}  // namespace
