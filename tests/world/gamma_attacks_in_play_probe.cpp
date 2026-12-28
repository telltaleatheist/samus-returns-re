// The game itself, without a window, with what the first Gamma Metroid of Area 2 does to Samus, who stands there and strikes back by the keyboard. It is told which attack to use: it rams her from the air, lands, stings
// her, is struck back in the middle of that, stings her so that she can't strike back, and makes the floor electric. Then it chooses for itself.
#include <cmath>
#include <set>

#include "gamma_in_play.h"

#include "game/graphics/animation_tree.h"
#include "game/graphics/shared_effects.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"

namespace {

using State = CAerialRammingAttack::State;

std::string action_of(const CEntity& who) {
    const CAnimationComponent* const its = animation_of(who);
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}
const CAttack* attack_of(const Gamma& it) { return dynamic_cast<CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }
void only(const Gamma& it, const char* attack) { it.ai->m_forced_attack = StringId(attack), it.ai->m_forced_preset = 0; }
float side_of(const Gamma& it) { return it.at().x < -4800 ? 1.0f : -1.0f; }

// It stings her once, and `then` says what came of it. She stands before it, and strikes when it comes at her if she is to.
struct Sting {
    uint32_t struck = 0, began = 0;
    float before = 0, least = 0;
    std::string with, ends;
    bool blocks = false;
    // Whether it is over.
    bool step(uint32_t since, const Gamma& it, const CAttack& which, bool strikes) {
        if (since == 0) *this = {}, before = least = energy(), press({});
        const std::string plays = action_of(*it.own);
        if (attack_of(it) == &which && !began) began = since + 1, with = plays, before = least = energy();
        least = std::min(least, energy());
        const bool comes = began && plays.find("init") == std::string::npos;
        if (strikes && comes && !struck && action_has(*it.own, strikes_when)) struck = since;
        if (strikes && !struck && comes && which.name() == StringId("STINGUNBLOCKABLE") && since > began + 30) struck = since;
        press(struck && since - struck < 4 ? std::vector{kStrikes} : std::vector<SDL_Scancode>{});
        blocks |= struck && action_of(her()) == "block";
        if (!began || attack_of(it) == &which) return false;
        ends = plays;
        press({});
        return true;
    }
    static constexpr const char* strikes_when = "Attack Fail Action";
};
Sting sting;

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) {
        const bool fights = goes_to_it(since);
        if (const Gamma it = gamma()) only(it, "AERIALRAMMING");   // from its first attack on: she stands near it, and has little energy yet
        if (!fights) return false;
        life_of(her())->set_most(599), is_well();
        return true;
    }},
    {"it rams her", 1500, [](uint32_t) {
        static uint32_t warned = 0, rammed = 0;
        static float fastest = 0, before = 0;
        const Gamma it = gamma();
        const CAerialRammingAttack& ram = it.ai->m_ram;
        if (ram.m_state == State::kWarns) ++warned, before = energy();
        if (warned == 20 && !rammed) save("gamma_warns");
        if (ram.m_state == State::kRams) ++rammed, fastest = std::max(fastest, it.moves->real_speed_length);
        if (ram.m_state == State::kRams && rammed % 2 == 0) save("gamma_rams_" + std::to_string(rammed));
        if (!rammed || ram.m_state > State::kOver) return false;
        std::printf("  it warned for %u steps and rammed for %u, with up to %.0f a second; it took %.0f\n", warned, rammed, double(fastest), double(before - energy()));
        check(warned >= 10 && rammed > 3 && fastest > 1500, "it warns, and rams faster than it flies otherwise");
        check(before - energy() > 0, "it comes upon her and takes her energy");
        return true;
    }},
    {"it lands", 900, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) is_well(), only(it, "LANDING");
        if (it.moves->is_flying() || it.moves->in_air || action_has(*it.own, "Landing") || it.ai->m_path.lines() == 0) return false;
        only(it, "STING");
        return true;
    }},
    {"it stings her", 900, [](uint32_t since) {
        const Gamma it = gamma();
        static uint32_t shown = 0;
        if (action_of(*it.own) == "attacksting" && ++shown % 3 == 0 && shown < 60) save("gamma_stings_" + std::to_string(shown));
        if (!sting.step(since, it, it.ai->m_sting, false)) return false;
        std::printf("  it began with %s and took %.0f\n", sting.with.c_str(), double(sting.before - sting.least));
        check(sting.with.starts_with("attackstinginit") && it.ai->m_last_sting == StringId(sting.with.c_str()), "it warns her in one of three ways, and knows which");
        check(sting.before - sting.least > 0, "it stings her and takes her energy");
        return true;
    }},
    {"she strikes it back", 900, [](uint32_t since) {
        const Gamma it = gamma();
        if (since == 0) is_well();
        if (action_of(*it.own) == "attacksynchrofail" && since % 5 == 0) save("gamma_countered_" + std::to_string(since));
        if (!sting.step(since, it, it.ai->m_sting, true)) return false;
        std::printf("  it plays %s, she blocks %d; it took %.0f\n", sting.ends.c_str(), sting.blocks, double(sting.before - sting.least));
        check(sting.struck && sting.blocks && sting.before == sting.least, "she strikes back as it stings, and loses nothing");
        check(sting.ends == "attacksynchrofail", "it is thrown off its sting");
        only(it, "STINGUNBLOCKABLE");
        return true;
    }},
    {"it stings her all the same", 900, [](uint32_t since) {
        const Gamma it = gamma();
        if (!sting.step(since, it, it.ai->m_unblockable_sting, true)) return false;
        std::printf("  it began with %s, she blocks %d; it took %.0f\n", sting.with.c_str(), sting.blocks, double(sting.before - sting.least));
        check(sting.with == "attackstingunblockeableinit" && sting.before - sting.least > 0 && sting.ends != "attacksynchrofail", "she can't strike this one back");
        only(it, "ELECTRIFY");
        return true;
    }},
    {"the floor is electric", 1500, [](uint32_t since) {
        static uint32_t began = 0, on = 0;
        static float before = 0;
        const Gamma it = gamma();
        if (since == 0) press({}), is_well(), before = energy();
        if (attack_of(it) == &it.ai->m_electrify && !began) began = since, before = energy();
        if (it.ai->m_electrify.m_is_on && attack_of(it) == &it.ai->m_electrify) ++on;
        if (on && on % 5 == 0) save("gamma_electrifies_" + std::to_string(on));
        if (!began || attack_of(it) == &it.ai->m_electrify) return false;
        std::printf("  the floor was electric for %u steps and took %.0f\n", on, double(before - energy()));
        check(it.moves->seconds_not_flying > 4, "not before it is on the ground for four seconds");
        check(std::fabs(float(on) / 30 - it.ai->settings().m_electrifies_for) < 0.1f, "the floor is electric for as long as its file says");
        check(before - energy() > 0, "she stands on it and loses energy");
        check(!shared_effects().m_electric_ground.m_taken, "then another creature may do it");
        only(it, "");
        return true;
    }},
    {"it chooses for itself", 3000, [](uint32_t since) {
        static const CAttack* last = nullptr;
        static std::vector<std::string> made;
        const Gamma it = gamma();
        life_of(her())->m_cannot_be_hurt = true;
        if (since % 90 == 0 && std::fabs(it.at().x - here().x) < 150) stands_at(her(), it.at().x + 300 * side_of(it), -4700);   // or it would stand upon her
        const CAttack* const now = attack_of(it);
        if (now && now != last) {
            made.push_back(now->name().c_str());
        }
        last = now;
        if (since < 2400) return false;
        for (const std::string& each : made) std::printf("  %s\n", each.c_str());
        check(made.size() > 12, "it makes one attack after another");
        check(std::set<std::string>(made.begin(), made.end()).size() >= 6, "all of its kinds, in the air and on the ground");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&doors_are);
    return play(8000, 14);
}
