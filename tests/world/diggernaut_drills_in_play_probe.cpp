// The Diggernaut attacks with its drills, in the game itself. In its first stage it whips them across, three times each time, and turns them; what comes next is drawn, one can go right over into the other, and none of the later
// stages' attacks comes, only its turning laser and the rocks between them. Samus stands to both sides of it, near and far, and is hit. Then she takes both its arms, and in the last stage it drives them into the floor: a wave runs along it to both sides, which hits her where the
// machine doesn't reach, and which she can jump over. The argument is as in `diggernaut_in_play`.
#include "diggernaut_in_play.h"

#include <algorithm>
#include <map>
#include <set>

#include "game/world/ai_attack_component.h"
#include "game/world/shock_wave.h"

namespace {

struct Came {
    int32_t often = 0, hit = 0;
};
std::map<std::string, Came> came;                    // by an attack's name, in this stage
std::map<std::string, int32_t> did;                  // and by action
std::set<int32_t> across;                            // how often it whipped its drills in one attack that wasn't broken off
int32_t went_over = 0;                               // from one attack right into another

const CAttack* attacks_with(const Machine& it) { return dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack))->m_attack; }

// What it does, each action once, and what that takes from her.
void look(const Machine& it, uint32_t since) {
    static std::string last;
    static const CAttack* attack = nullptr;
    static bool hit = false;
    static uint32_t begun = 0;
    static float had = 999;
    const CAttack* const now = attacks_with(it);
    const std::string action = plays(*it.own);
    if (now != attack) {
        went_over += now && attack;
        if (attack == &it.ai->m_whipping_drills && !it.ai->is_stunned()) across.insert(it.ai->m_whipping_drills.m_done);
        if (now) ++came[now->name().c_str()].often, hit = false;
        attack = now;
    }
    const float has = energy();
    if (now && has < had && !std::exchange(hit, true)) ++came[now->name().c_str()].hit;
    if (last != action || has < had) std::printf("  %u: %s, she %s at %.0f %.0f, energy %.0f\n", since, action.c_str(), plays(her()), double(here().x - it.at().x), double(here().y - it.at().y), double(has));
    if (last != action) ++did[action], begun = since, last = action;
    if (now && (since - begun) % 15 == 0) save("drills_" + action + "_" + std::to_string(since) + "_" + std::to_string(since - begun));
    had = has;
}

void tells() {
    for (const auto& [name, its] : came) std::printf("  %s came %d times and hit her in %d\n", name.c_str(), its.often, its.hit);
}

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"the first stage", 10600, [](uint32_t since) {
        const Machine it = machine();
        if (!it.ai->m_fights) return false;
        if (since % 300 == 1) {
            static const float kStands[] = {700, -700, 350, -350, 1000, -1000};
            stands_at(her(), it.at().x + kStands[since / 300 % 6] + 13 * float(first_number), kGround);
        }
        look(it, since);
        keeps_her_well();
        if (since < 10500) return false;
        tells();
        const Came whips = came["WHIPPINGDRILLS"], turns = came["ROTATINGDRILLS"];
        std::printf("  %d times right from one into another\n", went_over);
        check(whips.often > 3 && turns.often > 3 && came.contains("ROTATINGLASER1") && came.contains("ROCKTHROWING") && came.size() == 4, "it whips its drills and turns them, again and again, and does nothing else but turn its laser and throw rocks");
        check(whips.hit * 2 > whips.often && turns.hit * 2 > turns.often, "most of either hit her");
        check(across.size() == 1 && across.contains(3), "each time it whips them across three times");
        check(did["attackwhippingdrillsl2r"] && did["attackwhippingdrillsr2l"] && did["attackwhippingdrillsl2rturn"] && did["attackwhippingdrillsr2lturn"], "from the left and from the right, turning in between");
        check(went_over > 3 && did["attackrotatingdrills2whippingleft"] + did["attackrotatingdrills2whippingright"] > 0 && did["attackwhippingdrillsl2r2rotdrills"] + did["attackwhippingdrillsr2l2rotdrills"] > 0,
              "and goes right over from one into the other, with an action for that");
        return true;
    }},
    {"it is stunned", 4000, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "drills_stunned"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 4000, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "drills_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"the last stage", 9100, [](uint32_t since) {
        // First she stands beyond its drills, then she jumps over the waves.
        constexpr uint32_t kStands = 3900, kJumpsOver = 5100;
        static const StringId kWave("SHOCKWAVE");
        static std::set<const CEntity*> known;
        static int32_t sent = 0, to_both = 0, hit_standing = 0, hit_beside = 0, hit_jumping = 0, blows_jumping = 0;
        static bool showed = false, jumps = false;
        static float had = 999;
        const Machine it = machine();
        if (since == 0) came.clear(), did.clear();
        look(it, since);
        std::vector<const CFloorShockWaveComponent*> now;
        std::set<const CEntity*> there;
        for (const CEntity* const each : game_entities().m_stepped.m_entities)
            if (const auto* const wave = dynamic_cast<const CFloorShockWaveComponent*>(each->part(kWave)); wave && each->on) now.push_back(wave), there.insert(each);
        jumps |= since >= kStands && now.empty();
        int32_t begin = 0;
        for (const auto* const each : now) begin += !known.contains(each->entity);
        known = there;
        if (begin) sent += begin, to_both += begin == 2, blows_jumping += jumps;
        if (energy() < had && attacks_with(it) != &it.ai->m_piercing_lasers && attacks_with(it) != &it.ai->m_vortex && !begins(plays(*it.own), "grab")) {   // the hold comes of the vortex
            const bool beside = std::ranges::any_of(now, [](const CFloorShockWaveComponent* each) { return each->m_far < 100; });   // that one began where she stood
            ++(!jumps ? hit_standing : beside ? hit_beside : hit_jumping);
        }
        keeps_her_well(), had = energy();
        showed |= it.ai->m_crushing_drills.m_shows.get() != nullptr;
        if (!is_ignored() && begins(plays(her()), "relax") && now.empty()) stands_at(her(), it.at().x + (since / 300 % 2 ? 1000.0f : -1000.0f), kGround);
        press(is_ball() ? since % 16 < 8 ? std::vector{kUp} : kNone : jumps && !now.empty() ? std::vector{kJumps} : kNone);
        if (since < kStands + kJumpsOver) return false;
        press(kNone), tells();
        std::printf("  %d waves, %d pairs; hit %d times standing; jumping at %d blows %d times beside a drill and %d times farther off\n", sent, to_both, hit_standing, blows_jumping, hit_beside, hit_jumping);
        check(came["CRUSHINGDRILLS"].often > 5 && came.contains("MULTIPLEPIERCINGLASER") && came.contains("ABSORPTIONVORTEX") && came.size() == 3, "in the last stage it drives them into the floor, between its eight lasers and its vortex");
        check(showed && !it.ai->m_crushing_drills.m_shows.get() == (attacks_with(it) != &it.ai->m_crushing_drills), "what comes up from the floor is there for as long as that attack is");
        check(sent > 20 && to_both * 2 == sent, "at each blow a wave runs from either drill");
        check(hit_standing > 10, "they hit her where she stands, beyond the drills");
        check(blows_jumping > 10 && hit_jumping == 0, "and pass below her when she jumps");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 26100;
const int kChecks = 22;

}  // namespace
