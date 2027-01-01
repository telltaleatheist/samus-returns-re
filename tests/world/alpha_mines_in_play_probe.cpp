// The game itself, without a window, with the first Metroid's electric mines; what Samus does comes from the keyboard, and which attack comes next is told to its AI. It leaves mines as it flies about, which fall
// from it and go off at the ground and at her. Then it leaves a few in one pass over her. She shoots one out of the air, and at last its attacks come by chance again, among them both of these.
#include "alpha_by_keys.h"

#include <memory>
#include <set>
#include <utility>

#include "game/world/ai_attack_component.h"
#include "game/world/attack_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/fx_component.h"
#include "game/world/item_life.h"

namespace {

const char* attack_of(const Alpha& it) {
    const auto* const part = dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack));
    return part && part->m_attacks && part->m_attack ? part->m_attack->name().c_str() : "";
}

// A mine as it was at the last step.
struct Seen {
    EntityHandle mine;
    Vector3 at{0, 0, 0};
    float fell = 0;                                  // how far it has come down in one step
    bool gone = false;
};
// What the mine says of a hit, listened to.
struct Listens : BreakRule {
    BreakRule* its = nullptr;
    int* times = nullptr;
    bool breaks(Hit& hit) override {
        const bool does = its->breaks(hit);
        *times += does && hit.m_by == &her();
        return does;
    }
};
int shot = 0;                                        // so many she broke
std::vector<std::unique_ptr<Listens>> listening;
std::vector<Seen> mines;
void look_for_mines() {
    for (Seen& each : mines) {
        const CEntity* const mine = each.mine.get();
        if (!mine || mine->is_going) {
            if (!each.gone) std::printf("  one goes at %.0f %.0f, she is at %.0f %.0f with %.0f\n", double(each.at.x), double(each.at.y), double(here().x), double(here().y), double(energy()));
            each.gone = true;
            continue;
        }
        each.fell = each.at.y - mine->place.place().y;
        each.at = mine->place.place();
    }
    const CAlphaAIComponent& ai = *alpha().ai;
    for (const EntityHandle& handle : ai.m_mines) {   // all: the count is 0 again in the step in which the last one falls
        CEntity* const one = handle.get();
        if (!one || one->is_going) continue;
        if (std::ranges::any_of(mines, [&](const Seen& each) { return each.mine.get() == one; })) continue;
        const Vector3 at = one->place.place();
        mines.push_back({handle, at});
        auto& its = dynamic_cast<CItemLifeComponent&>(*one->way(Way::kLife));
        listening.push_back(std::make_unique<Listens>());
        listening.back()->its = std::exchange(its.m_rule, listening.back().get()), listening.back()->times = &shot;
        std::printf("  a mine at %.0f %.0f, the Metroid is at %.0f %.0f\n", double(at.x), double(at.y), double(alpha().at().x), double(alpha().at().y));
    }
}
size_t gone() { return size_t(std::ranges::count_if(mines, &Seen::gone)); }

const Part kParts[] = {
    {"she comes to it", 400, she_comes_to_it},
    {"it leaves mines", 1500, [](uint32_t since) {
        static bool began = false, glows = false;
        static float before = 0, fastest = 0;
        press({});
        const Alpha it = alpha();
        if (since == 0) it.ai->m_forced_attack = StringId("MINES"), before = energy();
        look_for_mines();
        for (const Seen& each : mines) fastest = std::max(fastest, each.fell);
        began |= std::string(attack_of(it)) == "MINES";
        glows |= it.ai->m_leaves_mines && it.ai->m_mine_in > 0;
        if (mines.size() == 3 && !mines[0].gone && !mines[2].gone) save("mines_" + std::to_string(since));
        if (!began || attack_of(it)[0] || gone() < mines.size()) return false;
        std::printf("  %zu mines, up to %.1f a step; it took %.0f\n", mines.size(), double(fastest), double(before - energy()));
        check(mines.size() >= 3 && glows, "it leaves mines as it flies about");
        check(fastest > 20, "they fall, faster and faster");
        check(!it.ai->m_leaves_mines, "it leaves no more after that");
        return true;
    }},
    {"it leaves a few over her", 1500, [](uint32_t since) {
        static bool began = false;
        static float before = 0;
        const Alpha it = alpha();
        if (before == 0) {                           // into the middle, away from the wall, and until no mine of another attack is left
            const bool goes = here().x < -3000;
            press({});
            if (goes) press({kRight});
            look_for_mines();
            if (goes || attack_of(it)[0] || gone() < mines.size()) return false;
            it.ai->m_forced_attack = StringId("SINGLEMINES"), before = energy(), mines.clear();
        }
        press({});
        look_for_mines();
        if (mines.size() == 2 && !mines[0].gone) save("over_her_" + std::to_string(since));
        began |= std::string(attack_of(it)) == "SINGLEMINES";
        if (began && !attack_of(it)[0] && gone() == mines.size() && energy() == before) began = false, mines.clear();   // not over her this time
        if (!began || attack_of(it)[0] || gone() < mines.size()) return false;
        std::printf("  %zu mines; it took %.0f, a mine takes %.0f, a grown one's %.0f\n", mines.size(), double(before - energy()), double(attack_damage("fDamageAlphaNewbornElectricMine")), double(attack_damage("fDamageAlphaElectricMine")));
        check(!mines.empty() && mines.size() <= 3, "it leaves up to three over her");
        const float each = attack_damage("fDamageAlphaNewbornElectricMine"), hit = (before - energy()) / each;
        check(hit >= 1 && hit <= float(mines.size()) && hit == float(int(hit)), "one goes off at her and takes her energy, or more do");
        return true;
    }},
    {"she shoots one", 1500, [](uint32_t since) {
        static uint32_t fired = 0;
        static float before = 0;
        const Alpha it = alpha();
        if (since == 0) before = energy(), shot = 0;
        if (since == 0) it.ai->m_forced_attack = StringId("MINES"), mines.clear();
        look_for_mines();
        if (shot) {
            press({});
            check(energy() == before, "she shoots one before it is down, and it does her no harm");
            return true;
        }
        // At the nearest one, in the one of eight directions that is nearest.
        const Seen* aim = nullptr;
        for (const Seen& each : mines)
            if (!each.gone && (!aim || std::fabs(each.at.x - here().x) < std::fabs(aim->at.x - here().x))) aim = &each;
        if (!aim) return press({kFreely}), false;
        const float angle = std::atan2(aim->at.y - here().y - 90, aim->at.x - here().x) * 180 / 3.14159265f;
        const int way = int(std::lround(angle / 45));
        std::vector<SDL_Scancode> keys{kFreely};
        if (std::abs(way) < 2) keys.push_back(kRight);
        if (std::abs(way) > 2) keys.push_back(kLeft);
        if (way > 0 && way < 4) keys.push_back(kUp);
        if (since - fired >= 6) fired = since;
        if (since - fired < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
    {"its attacks come by chance", 4000, [](uint32_t since) {
        static std::set<std::string> seen;
        press({});
        const Alpha it = alpha();
        if (since == 0) it.ai->m_forced_attack = StringId("");
        life_of(her())->set_life(99, false);         // she stands there for long
        const std::string now = attack_of(it);
        if (!now.empty() && seen.insert(now).second) std::printf("  %s\n", now.c_str());
        if (seen.size() < 3) return false;
        check(seen == std::set<std::string>{"MINES", "RAMMING", "SINGLEMINES"}, "the newborn rams and leaves both kinds of mines, and nothing else");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(8000, 9); }
