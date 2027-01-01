// The game itself, without a window, with the whole fight against the Diggernaut of Area 7 played by key presses alone: from its door through its three stages, its death, the Power Bomb and its wreck to the door behind it.
// Before that Samus gets what a player has who comes there; from the door on nothing is set, neither her place, nor her energy, nor anything of the machine's.
// The argument is what the random numbers begin with, moves when she comes, and says which arm goes first. Its tens say which attacks she stands still for, once for each until it hits her:
// with 1 to 5 those of `kLetHit`, with none she keeps out of the way of each. No more of them than she can bear with the energy she comes with: what a rock drops is luck, and in the last stage nothing drops any.
#include "diggernaut_player.h"
#include "diggernaut_after_in_play.h"

#include <map>

namespace {

constexpr float kMostEnergy = 399, kMissilesHeld = 84;
constexpr size_t kAttacks = 9;

struct Tale { int often = 0, hit = 0, missed = 0; float took = 0; };
std::map<std::string, Tale> tale;                    // by attack
// The attacks that hit her once because she stands still for them.
const std::vector<const char*> kLetHit[] = {{}, {"WHIPPINGDRILLS", "ROTATINGLASER1"}, {"ROTATINGDRILLS", "ROCKTHROWING", "ROCK+LASER"}, {"ROTATINGLASER2", "MULTIPLEPIERCINGLASER"}, {"ABSORPTIONVORTEX"}, {"CRUSHINGDRILLS"}};
size_t lets = 0;                                     // which of them
const std::vector<const char*>& let_hit() { return kLetHit[lets]; }
bool lets_it_hit(const std::string& name) { return std::ranges::any_of(let_hit(), [&](const char* each) { return name == each; }); }
// Its head is left alone until those that come only in this stage did.
bool spares_head() {
    static constexpr const char *kOfFirst[] = {"WHIPPINGDRILLS", "ROTATINGDRILLS", "ROCKTHROWING", "ROTATINGLASER1"}, *kOfSecond[] = {"ROCK+LASER", "ROTATINGLASER2", "ABSORPTIONVORTEX"}, *kOfLast[] = {"CRUSHINGDRILLS", "MULTIPLEPIERCINGLASER"};
    const int32_t stage = eyes.it.ai->m_preset;
    return std::ranges::any_of(stage == 0 ? std::span<const char* const>(kOfFirst) : stage == 1 ? kOfSecond : std::span<const char* const>(kOfLast), [](const char* each) { return lets_it_hit(each) && !tale[each].hit; });
}

// What each attack does to her; one counts until the next begins. True as long as she should stand still for it.
bool counts() {
    static const CAttack* was = nullptr;
    static std::string name = "nothing yet";
    static float had = 0;
    static bool is_attack = false, is_hit = false, waits = false, was_stunned = false;
    static uint32_t pictures = 0;
    const bool stunned = eyes.it.ai->is_stunned();
    const CAttack* const now = begins(eyes.does.c_str(), "attackrockthrowing2") ? was : eyes.attack;   // the last rocks still fall
    if ((now && now != was) || stunned != was_stunned) {
        if (is_attack && !is_hit && !stunned) ++tale[name].missed;
        is_attack = now && !stunned;
        name = stunned ? eyes.it.ai->m_preset == 2 ? "the ring" : "the drills on the floor" : is_attack ? now->name().c_str() : "nothing yet";
        is_hit = false, pictures = 0;
        if (is_attack) ++tale[name].often;
        const float worst = name == "ABSORPTIONVORTEX" ? 300 : begins(name.c_str(), "ROCK") ? 75 : 150;
        waits = is_attack && lets_it_hit(name) && !tale[name].hit && energy() > worst + 50;
    }
    was = now, was_stunned = stunned;
    if (energy() < had) {
        Tale& its = tale[name];
        std::printf("  %u: %s takes %.0f at %.0f %.0f, %s\n", eyes.since, name.c_str(), double(had - energy()), double(eyes.x), double(eyes.y), eyes.does.c_str());
        if (its.hit++ == 0) save("hit_by_" + name);
        its.took += had - energy(), is_hit = true, waits = false;
    }
    had = energy();
    if (is_attack && tale[name].often == 1 && pictures < 12 && eyes.since % 25 == 0) save("at_" + name + "_" + std::to_string(100 + pictures++));
    // Of the three turning beams not before their last round: thrown out of step with them she would be hit by the next ones too.
    return waits && (name != "ROTATINGLASER2" || (laser_turns(eyes.it) && eyes.t > 340));
}
void tells() {
    for (const auto& [name, its] : tale) std::printf("  %s: %d times, missed her %d times, hit her %d times and took %.0f\n", name.c_str(), its.often, its.missed, its.hit, double(its.took));
}

const Part kGetsItsThings = {"what she has with her", 60, [](uint32_t since) {
    if (since > 0) return since > 30;
    lets = std::min<size_t>(first_number / 10, std::size(kLetHit) - 1), first_number %= 10;
    for (const char* item : {"ITEM_SPIDER_BALL", "ITEM_SPACE_JUMP", "ITEM_HIGH_JUMP_BOOTS", "ITEM_SCREW_ATTACK"}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
    for (const char* item : {"ITEM_WEAPON_MISSILE_MAX", "ITEM_WEAPON_MISSILE_CURRENT"}) script::call("Game.SetItemAmount", {"Samus", item, kMissilesHeld});
    script::call("Game.OnPrimaryGunsPropertiesChanged");   // as an item's script does: the Plasma Beam is in her hand
    life_of(her())->set_most(kMostEnergy), life_of(her())->set_life(kMostEnergy, false);
    return false;
}};

const Part kFights = {"the fight", 60000, [](uint32_t since) {
    static bool was_stunned = false, stunned_in[3] = {};
    static uint32_t rides = 0;
    look(since);
    const bool waits = counts();
    if (life_of(her())->is_dead()) return check(false, "she lives"), tells(), std::exit(1), true;
    const CManicMinerBotAIComponent& ai = *eyes.it.ai;
    const bool stunned = ai.is_stunned(), dies = eyes.it.life->is_dead();
    if (std::exchange(was_stunned, stunned) != stunned) {
        std::printf("  %u: %s in stage %d, energy %.0f, %.0f missiles, contacts left %d\n", since, stunned ? "stunned" : "up again", ai.m_preset, double(energy()), double(has("ITEM_WEAPON_MISSILE_CURRENT")), left_of(ai.m_ring.m_big));
        if (stunned) stunned_in[ai.m_preset] = true;
    }
    if (stunned && since % 20 == 0) save("stunned_" + std::to_string(ai.m_preset) + "_" + std::to_string(10000 + since));
    if (const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her().way(Way::kMovement)); ball && ball->moves_as == BallWay::kRidesAlong) ++rides;
    if (dies) {
        press(kNone), tells();
        std::printf("  %u: it dies, energy %.0f, %.0f missiles\n", since, double(energy()), double(has("ITEM_WEAPON_MISSILE_CURRENT")));
        check(stunned_in[0] && stunned_in[1] && stunned_in[2], "her missiles, and her bombs in its vortex, stun it in each of its three stages");
        check(ai.m_lost_left && ai.m_lost_right, "she goes up the drills on the floor, drops into them from above, and her bombs take both its arms");
        check(rides > 60 && left_of(ai.m_ring.m_big) == 0 && left_of(ai.m_ring.m_small) == 0, "she rides the ring as the Spider Ball, and her bombs take all its contacts: it dies");
        const auto missed = std::ranges::count_if(tale, [](const auto& each) { return each.second.missed > 0; });
        if (let_hit().empty()) check(missed == kAttacks, "each of its nine attacks comes, and misses her when she keeps out of its way");
        else check(std::ranges::all_of(let_hit(), [](const char* each) { return tale[each].hit > 0; }), "each attack that she stands still for hits her");
        return true;
    }
    if (stunned) press(ai.m_preset == 2 ? at_ring() : at_drill(ai.m_lost_right || (!ai.m_lost_left && first_left())));
    else if (waits) press(in_air() ? Keys{} : runs_to(eyes.x > 0 ? 200.0f : -200.0f, 40));
    else if (Keys keys = plays_on(); spares_head() && !find(eyes.bad, "rock")) std::erase(keys, kFires), press(keys);
    else press(keys);
    return false;
}};

const Part kParts[] = {kGetsItsThings, kToItsDoor, kItComes, kFights, kItsLastScene, kTakesPowerBomb, kUpToWall, kLaysPowerBomb, kThroughDoor};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 70000;
const int kChecks = 16;

}  // namespace
