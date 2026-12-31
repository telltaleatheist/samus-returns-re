// The game itself, without a window, with Ridley on the surface in his third stage: his grab, to either side, of Samus and of the ball in the air, while one on the ground gets away; and the Baby that drains him, in all four takes,
// after each of which he rushes at her. The argument is what the random numbers begin with.
#include "ridley_attacks_in_play.h"

#include "game/world/grab_component.h"
#include "game/world/player_change.h"

namespace {

enum class Does { kStands, kIsBall, kIsBallInAir, kRunsUnder, kStrikes };

// He rests before the middle of his room and looks to that side, and she stands so far before him.
bool set_out(const Ridley& it, float side, float ahead, float height) {
    static uint32_t waits = 0;
    if (!rests(it) || side_of(it) != side || side * (it.at().x - kMiddle) > 0 || side * (it.at().x - kMiddle) < -1200) {
        if (rests(it) && waits++ % 40 == 0) it.own->put_at({kMiddle - side * 600, it.at().y, 0}), stands_at(her(), kMiddle + side * ahead, height);
        return false;
    }
    waits = 0;
    stands_at(her(), it.at().x + side * ahead, height);
    return true;
}

struct Grabs {
    const char* name;                                // of the picture and the checks
    float side;                                      // that he looks to
    Does does;
    float ahead;                                     // how far before him she stands
    bool holds;                                      // he takes hold of her
};

bool grabs(uint32_t since, const Grabs& what) {
    static bool is_ready = false;
    static uint32_t began = 0, blows = 0, held = 0;
    static std::string seen;
    static float lost = 0;
    const Ridley it = ridley_now();
    if (since == 0) is_ready = false;
    const float loses = since ? 1099 - life_of(her())->life() : 0;
    keeps_her_well();
    stays_as_he_is(it);
    const bool is_ball = her().way(Way::kMorphBallMovement);
    if (!is_ready) {
        press(kNone), hold_attacks(it, "none of them");
        if (since < 30 || his_fire() || !set_out(it, what.side, what.ahead + 40 * float(first_number), kFloor)) return false;
        is_ready = true, began = since, blows = held = 0, lost = 0, seen.clear();
        return false;
    }
    const std::string now = plays(*it.own);
    const bool does = now.rfind("attackgrab", 0) == 0 || now.rfind("grabridley", 0) == 0;
    hold_attacks(it, seen.empty() ? "GRAB" : "none of them");
    if (does && (seen.size() < now.size() || seen.substr(seen.size() - now.size()) != now)) seen += (seen.empty() ? "" : " ") + now;
    const CGrabComponent* const hers = grab_of(her());
    if (hers && hers->m_target.get() == it.own) ++held, blows += loses > 0;
    lost += std::max(loses, 0.0f);
    const bool as_ball = what.does == Does::kIsBall || what.does == Does::kIsBallInAir;
    if (as_ball && now == "attackgrabinit" && !is_ball) ask_for_ball(*g_game, true, true);
    if (what.does == Does::kIsBallInAir && now == "attackgrab") her().put_at({here().x, kFloor + 100, 0});
    press(kNone);
    if (does && (since - began) % 6 == 0) save(std::string(what.name) + "_" + std::to_string(1000 + since - began));
    if (since - began < 700 && (seen.empty() || does || (held && plays(her()) != "relax"))) return false;
    const std::string name = what.name;
    std::printf("  %s: %s; held for %u steps, %u blows, she lost %.0f in %u steps; %s\n", what.name, seen.c_str(), held, blows, double(lost), since - began, is_ball ? "a ball" : plays(her()).c_str());
    if (what.holds) {
        const std::string which = what.side > 0 ? "grabridleysamusright" : "grabridleysamusleft";
        check(seen.find(which + "init " + which + " " + which + "end") != std::string::npos && held > 200, name + ": he carries her to the end of his room");
        check(blows == 3 && lost == 3 * 100, name + ": and beats her three times");
        check(!is_ball && !hers->is_in_grab() && plays(her()) == "relax" && std::fabs(here().y - kFloor) < 5, name + ": then she stands there, free");
    } else {
        check(!held && lost == 0 && seen.rfind("attackgrabinit attackgrab attackgrab", 0) == 0, name + ": he misses her");
        if (is_ball) ask_for_samus(*g_game, true, true, StandsUp::kUpright, StringId(""), false);
    }
    check(!is_on_foot(it) && std::fabs(it.at().y - it.ai->m_room.least.y - it.ai->settings().m_flies_at) < 60, name + ": he flies as before");
    return true;
}
template <const auto& kWhat> bool grab(uint32_t since) { return grabs(since, kWhat); }

constexpr Grabs kLeftwards{"to_the_left", -1, Does::kStands, 1500, true}, kRightwards{"to_the_right", 1, Does::kStands, 1500, true}, kOfBall{"of_the_ball", -1, Does::kIsBallInAir, 1500, true};
constexpr Grabs kOverBall{"over_the_ball", 1, Does::kIsBall, 1500, false};

struct Drained {
    const char* name;                                // of the take
    float side;                                      // of her, from him
    bool second, on_foot;
    Does does;                                       // as he rushes at her
};

bool drained(uint32_t since, const Drained& what) {
    static uint32_t began = 0, over = 0;
    static std::string seen;
    static float lost = 0, before = 0, best = 0, had = 0;
    const Ridley it = ridley_now();
    if (since == 0) began = over = 0, it.ai->m_moves_so_for = 0;
    if (!began) keeps_her_well(), had = life_of(her())->life();
    const float loses = had - life_of(her())->life();
    had = life_of(her())->life();
    const CCharClassRidleyAIComponent& its = it.ai->settings();
    const std::string now = plays(*it.own), name = what.name;
    const std::vector<SDL_Scancode> aims{kFreely};
    if (!began) {
        press(kNone), hold_attacks(it, is_on_foot(it) == what.on_foot ? "none of them" : what.on_foot ? "LANDING" : "TAKEOFF");
        if (is_on_foot(it) != what.on_foot) return it.ai->m_wants = what.on_foot ? State::kWalking : State::kFlying, false;
        stays_as_he_is(it);
        if (since < 30 || his_fire() || !set_out(it, what.side, 900 + 40 * float(first_number), kFloor)) return false;
        began = since, seen.clear(), lost = 0;
        it.ai->m_was_drained[0] = what.second, it.ai->m_was_drained[1] = false;
        it.life->set_life(it.life->most() * its.preset_from(2) * (what.second ? its.m_drained_second : its.m_drained_first) + 1, false);
        hits(it, kPlasmaBeam, 1000, "head");
        return false;
    }
    stays_as_he_is(it), hold_attacks(it, "none of them");
    if (seen.size() < now.size() || seen.substr(seen.size() - now.size()) != now) seen += (seen.empty() ? "" : " ") + now;
    if (since == began + 1) check(now == (what.on_foot ? "drainedinit" : "airdrainedinit") && life_of(her())->m_only_reacts, name + ": he staggers, and nothing hurts her");
    if (g_cutscenes.plays() && !over) {
        press(kNone);
        if (since % 6 == 0) save(name + "_" + std::to_string(1000 + since - began));
        if (since - began == 40) {
            check(g_cutscenes.take().is_played() && std::string(g_cutscenes.take().m_name.c_str()).find(name) != std::string::npos, name + ": the take for that side plays");
            const auto has_model = [](const TakeActor& each) { CComponent* const model = each.m_plays->m_entity->way(Way::kModelUpdater); return model && model->drawn_model(); };
            check(std::ranges::all_of(g_cutscenes.take().m_actors, has_model), name + ": the Baby is seen in it, and both of them");
            before = it.life->life(), life_of(her())->set_life(300, false), had = 300, best = 0;
        }
        return false;
    }
    if (since - began < 40) return false;
    if (!over) {
        over = since;
        check(is_on_foot(it) && !life_of(her())->m_only_reacts && it.ai->m_was_drained[what.second] && it.ai->next_drain() == CRidleyAIComponent::Drain::kNone && it.life->life() == before, name + ": he is on foot, it costs him nothing, and it comes no more");
    }
    lost += std::max(loses, 0.0f), best = std::max(best, life_of(her())->life());
    const float apart = std::fabs(it.at().x - here().x);
    const bool held = now == "drainedfail" || now == "grabsamusridley";
    std::vector<SDL_Scancode> keys;
    if (what.does == Does::kStrikes) keys = held ? since % 8 < 3 ? std::vector{kFreely, kFires} : aims : now == "drained" && since - over >= 18 && apart < 950 ? std::vector{kStrikes} : kNone;
    if (what.does == Does::kRunsUnder && now == "drained") keys = {what.side > 0 ? kRight : kLeft, kJumps};
    press(keys);
    if (since % 6 == 0 && !rests(it)) save(name + "_" + std::to_string(1000 + since - began));
    if (!rests(it) || since - over < 60) return false;
    std::printf("  %s: %s; she lost %.0f, he %.0f\n", what.name, seen.c_str(), double(lost), double(before - it.life->life()));
    check(best == 500, name + ": the Baby has given her 200 energy");
    if (what.does == Does::kStands) check(lost > 0, name + ": then he rushes at her");
    if (what.does == Does::kRunsUnder) check(lost == 0, name + ": she gets away from his rush");
    if (what.does == Does::kStrikes) {
        check(seen.find("drained drainedfail grabsamusridley") != std::string::npos && it.life->life() < before - 100, name + ": she strikes him back, and what she fires as she holds him hurts him");
        check(!is_on_foot(it), name + ": then he flies");
    }
    return true;
}
template <const auto& kWhat> bool drain(uint32_t since) { return drained(since, kWhat); }

constexpr Drained kOnceLeft{"ridleydrained01", 1, false, false, Does::kStands}, kOnceRight{"ridleydrained02", -1, false, true, Does::kStrikes};
constexpr Drained kAgainLeft{"ridleydrained03", 1, true, true, Does::kStrikes}, kAgainRight{"ridleydrained04", -1, true, false, Does::kRunsUnder};

const Part kParts[] = {
    {"goes in", 400, [](uint32_t) { press(std::vector{kRight}); return g_cutscenes.plays(); }},
    {"the scene", 1200, [](uint32_t) { press(kNone); return !g_cutscenes.plays(); }},
    {"the second stage", 2000, [](uint32_t since) { return changes(since, 1, "airpresetchange"); }},
    {"the third stage", 2000, [](uint32_t since) { return changes(since, 2, "presetchange"); }},
    {"takes off", 1500, [](uint32_t since) {
        const Ridley it = ridley_now();
        keeps_her_well(), press(kNone), hold_attacks(it, "TAKEOFF");
        if (since == 0) it.ai->m_is_to_for = 0;
        return !is_on_foot(it) && rests(it);
    }},
    {"a grab to the left", 2000, grab<kLeftwards>},
    {"and to the right", 2000, grab<kRightwards>},
    {"over a ball on the ground", 2000, grab<kOverBall>},
    {"but of one in the air", 2000, grab<kOfBall>},
    {"the Baby drains him, she to his right", 2000, drain<kOnceLeft>},
    {"and to his left", 2000, drain<kOnceRight>},
    {"for the second time", 2000, drain<kAgainLeft>},
    {"and to his left", 2000, drain<kAgainRight>},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&strikes);   // of other tests
    return play(17000, 50);
}
