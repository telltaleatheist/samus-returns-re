// The game itself, without a window: the first Zeta Metroid of Area 4 leaps over Samus and turns to her, or runs on when she is still before it; it bites her; and when she strikes back as it comes, and
// shoots, she takes hold of it. Which attack is next the test says, and where she stands as it begins; the rest is the game.
#include "zeta_in_play.h"

#include <cstring>

#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/grab_component.h"
#include "game/world/zeta_attacks.h"

namespace {

using Surface = CZetaMovement::Surface;

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}
bool is_at(const Zeta& it, const char* action) { return std::strcmp(plays(*it.own), action) == 0; }

// What it did since the last part, each once.
std::vector<std::string> did;
void look(uint32_t since) {
    const Zeta it = zeta();
    if (!did.empty() && did.back() == plays(*it.own)) return;
    did.emplace_back(plays(*it.own));
    std::printf("  %u: %s at %.0f %.0f looks %.0f, she %s at %.0f, life %.0f\n", since, did.back().c_str(), double(it.at().x), double(it.at().y), double(it.moves->look.x), plays(her()), double(here().x), double(life_of(her())->life()));
}
bool did_one_of(std::initializer_list<const char*> names) {
    return std::ranges::any_of(did, [&](const std::string& one) { return std::ranges::any_of(names, [&](const char* each) { return one == each; }); });
}
void next(const char* attack) {
    did.clear();
    press({});
    zeta().ai->m_forced_attack = StringId(attack);
    // As if it had just come to that surface: after enough attacks there, or four seconds without one, it would leave it first.
    zeta().ai->m_attacks_here = 0, zeta().ai->m_since_attack_here = 0;
    life_of(her())->set_life(599, false);
}
void stands_before(const Zeta& it, float far) { stands_at(her(), it.at().x + it.moves->look.x * far, 3950); }
bool can_begin(const Zeta& it) { return it.moves->surface == Surface::kFloor && is_at(it, "relax"); }

const Part kParts[] = {
    {"in", 1500, [](uint32_t since) {
        press(since % 40 == 30 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        const Zeta it = zeta();
        if (it) press({});
        if (!it || !it.ai->m_fights) return false;
        life_of(her())->set_most(599);
        return true;
    }},
    {"it leaps over her", 200, [](uint32_t since) {
        const Zeta it = zeta();
        static float from = 0, highest = 0;
        if (since == 0) next("JUMP"), stands_before(it, 650), from = it.at().x;
        look(since);
        highest = std::max(highest, it.at().y);
        if (did.back().starts_with("jump") && since % 4 == 0) save("zeta_leaps_" + std::to_string(since));
        if (did.back() != "relax" || did.size() < 3) return false;
        check(did_one_of({"jumpturn"}) && highest > it.ai->m_arena.least.y + 600, "it leaps over her, and turns as it comes down behind her");
        check(it.at().x < here().x && it.moves->look.x == 1 && from - it.at().x > 1300 && life_of(her())->life() == 599, "it looks to her again, and she is unharmed");
        check(it.ai->m_attacks_here == 0, "a leap doesn't count among its attacks there");
        return true;
    }},
    {"it leaps and runs on", 200, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) next("JUMP"), stands_before(it, 650);
        look(since);
        if (did.back() == "jump") stands_at(her(), -9100, 3950);
        if (did.back() == "jump2run" && since % 4 == 0) save("zeta_runs_on_" + std::to_string(since));
        if (it.moves->surface == Surface::kFloor) return false;
        check(did_one_of({"jump2run"}) && !did_one_of({"jumpturn"}), "she is still before it as it comes down: it runs on, and leaves the floor");
        return true;
    }},
    {"down again", 900, [](uint32_t since) {
        const Zeta it = zeta();
        // Without an attack it stays up there for good: only when she is gone does it come down.
        it.ai->m_forced_attack = StringId("none");
        stands_at(her(), -8843, 3950);
        return since > 150 && can_begin(it);
    }},
    {"it bites her", 300, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t from = 0;
        if (since == 0) next("BITE"), stands_before(it, 330);
        look(since);
        if (did.back() == "attackbite" && !from) from = since;
        if (from && since - from < 24 && (since - from) % 4 == 0) save("zeta_bites_" + std::to_string(since - from));
        if (!from || did.back() == "attackbite") return false;
        check(did_one_of({"attackbiteinit", "attackbiteinitlonger", "attackbiteinitshorter"}) && did[did.size() - 3] == it.ai->m_last_bite.c_str(), "it warns her in one of three ways, and knows which");
        check(life_of(her())->life() == 599 - 160 && it.ai->m_attacks_here == 1, "it bites her, for 160 of her energy");
        it.ai->m_forced_attack = StringId("none");
        return true;
    }},
    {"it stands again", 900, [](uint32_t) {
        const Zeta it = zeta();
        it.ai->mean(CZetaAIComponent::Means::kToFloor);
        it.ai->m_attacks_here = 0;
        return can_begin(it);
    }},
    {"she strikes back", 300, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t comes = 0;
        if (since == 0) next("BITE"), stands_before(it, 330);
        look(since);
        if (did.back() == "attackbite") ++comes;
        press(comes >= 7 && comes < 11 ? std::vector{kStrikes} : std::vector<SDL_Scancode>{});
        if (did.back() != "attacksynchrofail") return false;
        save("zeta_struck_back");
        check(life_of(her())->life() == 599, "she strikes it back as it comes, and loses nothing");
        return true;
    }},
    {"she takes hold of it", 400, [](uint32_t since) {
        const Zeta it = zeta();
        const CGrabComponent& holds = *grab_of(*it.own);
        static uint32_t began = 0;
        static float before = 0;
        look(since);
        press(!began && since % 8 < 3 ? std::vector{kFreely, kMissiles, kFires} : began && since % 8 < 3 ? std::vector{kMissiles, kFires} : std::vector{kMissiles});
        if (!began && holds.is_in_grab()) began = since, before = it.life->life();
        if (began && (since - began) % 12 == 0) save("zeta_held_" + std::to_string(since - began)), std::printf("  %u: it at %.0f %.0f\n", since - began, double(it.at().x), double(it.at().y));
        if (!began || holds.is_in_grab()) return false;
        check(did_one_of({"grabsamuszeta"}) && since - began > 150 && it.life->life() < before, "a missile, and she has hold of it; what she fires there hurts it");
        check(it.at().x > it.ai->m_arena.least.x + 100 && it.at().x < it.ai->m_arena.most.x - 100, "and that ends inside of its arena");
        check(it.ai->m_means == CZetaAIComponent::Means::kToCeiling && it.ai->m_attacks_here > 100, "then it means to go to the ceiling");
        return true;
    }},
    {"up", 300, [](uint32_t since) { look(since); return zeta().moves->surface == Surface::kCeiling; }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&its_door_is);   // of the other tests
    return play(5000, 11);
}
