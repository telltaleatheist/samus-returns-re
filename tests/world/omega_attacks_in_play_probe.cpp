// The game itself, without a window: how the Omega Metroid of Area 7 attacks Samus from near by. She stands before it, and it chooses. While its shell is whole it slaps her, strikes her with its tail and
// goes after her with its claws, up to three strokes. Once its chest is open it bites as well, warning her in one of three ways that is never the last one again. When she is farther off it leaps at her,
// in one of three widths. At the end of its arena, with her beyond it, it stops all but the leap after two seconds. The argument is what the random numbers begin with, and moves when she comes and where she stands.
#include "omega_in_play.h"

#include <map>
#include <set>

#include "game/world/ai_attack_component.h"

namespace {

constexpr float kEnergy = 5000, kFloor = 7650;     // where she stands

struct Came {
    int32_t often = 0, hit = 0;
};
std::map<std::string, Came> came;                    // by an attack's name, since the last part
std::map<std::string, int32_t> did;                  // and by action
std::vector<std::string> bites;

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
void tell() {
    for (const auto& [name, each] : came) std::printf("  %s: %d times, %d hit\n", name.c_str(), each.often, each.hit);
}

const Part kParts[] = {
    {"the first seal", 1500, opens_first_seal},
    {"through the door", 700, comes_in},
    {"it comes", 900, [](uint32_t) { return !g_cutscenes.plays() && omega().ai->m_fights; }},
    {"from near by", 5000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins();
        look(since);
        if (stands(it) && std::fabs(here().x - it.at().x) > 500) puts_before(it, 380 + 5 * float(first_number));
        if (since < 1200 || !stands(it) || did["attackclaw3"] + did["attackclaw3fast"] == 0 || did["attacktail2"] == 0 || came["SLAP"].hit == 0) return false;
        tell();
        check(came["CLAW"].hit > 0 && came["TAIL"].hit > 0 && came["SLAP"].hit > 0, "its claws, its tail and its slap each hit her");
        check(did["attacktail1end"] > 0, "the first time it strikes once with its tail, later twice");
        check(!came.contains("BITE"), "with its shell whole it doesn't bite");
        return true;
    }},
    {"it bites", 5000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins(), hits(it, kMissile, "chest", 5000);
        look(since);
        if (it.ai->m_has_shell) return false;
        it.ai->m_shell_recovered = 1;                // it stays open
        if (stands(it) && std::fabs(std::fabs(here().x - it.at().x) - 360) > 20) puts_before(it, 360);
        if (!stands(it) || bites.size() < 6) return false;
        tell();
        check(came["BITE"].hit > 2, "its chest is open, and it bites her");
        bool twice = false;
        for (size_t i = 1; i < bites.size(); ++i) twice |= bites[i] == bites[i - 1];
        check(!twice && std::set(bites.begin(), bites.end()).size() > 1 && bites.back() == it.ai->m_last_bite.c_str(), "it warns her in several ways, never twice in the same");
        return true;
    }},
    {"it leaps", 6000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins();
        look(since);
        if (did["attackcrushingjump"] && did["attackcrushingjumpshorter"] && did["attackcrushingjumpshortest"] && stands(it)) {
            tell();
            check(came["CRUSHINGJUMP"].hit > 0, "it leaps at her from farther off, in three widths for how far she is, and comes down on her");
            return true;
        }
        // It walks to her until it leaps, so from so far off it comes to do each.
        if (since % 80 == 0) puts_before(it, !did["attackcrushingjump"] ? 1650 : !did["attackcrushingjumpshorter"] ? 1300 : 900);
        return false;
    }},
    {"at the end", 3000, [](uint32_t since) {
        // In the corner, where she can't be pushed away from it.
        const Omega it = omega();
        static int32_t calm = 0;
        if (since == 0) begins(), it.own->put_at({-1400, it.at().y, it.at().z});
        if (since == 1) stands_at(her(), -1850, kFloor);
        look(since);
        if (it.ai->m_at_end_for < 2 || !stands(it)) return calm = 0, false;
        if (++calm < 300) return false;
        std::printf("  %.1f seconds there\n", double(it.ai->m_at_end_for));
        check(true, "at the end of its arena, with her beyond it, it stops after two seconds");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);
    return play(20000, 10);
}
