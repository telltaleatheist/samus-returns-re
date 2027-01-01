// The game itself, without a window: the whole fight against the Omega Metroid of Area 7, from the scene to its death. Samus is played with the keys alone: she goes where her missiles meet its chest from below,
// fires, strikes its bite back and fires while she holds it. Neither she nor the Omega is ever put anywhere. She has the energy of eleven tanks and is given it back when it runs low, which is counted; and she
// holds her fire near the end until it has made all its attacks. The argument is what the random numbers begin with, and moves when she comes.
#include "omega_attacks_in_play.h"

#include "game/graphics/model_object.h"
#include "game/world/dna_taking.h"
#include "game/world/grab_component.h"
#include "game/world/model_component.h"

namespace {

constexpr float kTanks = 1099, kLow = 400;
uint32_t fills = 0, fired = 0, strikes = 0, holds_of_it = 0;

const std::set<std::string> kAll{"CLAW", "BITE", "CRUSHINGJUMP", "SLAP", "TAIL", "PLASMASTREAM", "PLASMAFRONT", "PLASMAARC", "EARTHQUAKE", "PLASMAPOOL"};
bool has_all() { return std::ranges::all_of(kAll, [](const std::string& each) { return came.contains(each); }); }

// Steps in which it still waits for the first attack that it chose after that one's time is up; and the longest that it waited for one.
uint32_t overdue = 0;
float longest = 0;
void look_at_waiting(const Omega& it) {
    const auto* const attacks = dynamic_cast<const CAIAttackComponent*>(it.own->way(Way::kAIAttack));
    if (!it.ai->m_chosen || it.ai->m_is_other || attacks->m_attacks) return;
    const auto* const preset = dynamic_cast<const CAttackPreset_Default*>(it.ai->m_chosen->preset(it.ai->m_preset));
    if (!preset || preset->m_abuse_time < 0) return;
    longest = std::max(longest, it.ai->m_waited), overdue += it.ai->m_waited >= preset->m_abuse_time;
}

// What she does in this step.
std::vector<SDL_Scancode> plays_on(const Omega& it, uint32_t since) {
    static uint32_t struck = 0;
    const char* const does = plays(*it.own);
    const bool holds_fire = !it.ai->m_has_shell && !has_all() && it.life->life() < it.life->m_most * 0.35f;
    if (grab_of(*it.own)->is_in_grab()) return since % 8 < 3 && !holds_fire ? std::vector{kMissiles, kFires} : std::vector{kMissiles};
    if (is(does, "attackbite") && action_has(*it.own, "Attack Fail Action")) {
        if (!struck) struck = since, ++strikes;
        return since - struck < 4 ? std::vector{kStrikes} : std::vector<SDL_Scancode>{};
    }
    struck = 0;
    if (std::strncmp(does, "attackbite", 10) == 0) return {};                        // she waits for it
    // A missile in its open chest while it reels from that begins the hold; from where she struck she can't aim at it, so she runs under it first.
    const bool reels = is(does, "attacksynchrofail");
    Collider& chest = *dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find_kind(StringId("chest"));
    chest.find_bounds();
    const Vector3 at{(chest.m_bounds.least.x + chest.m_bounds.most.x) / 2, (chest.m_bounds.least.y + chest.m_bounds.most.y) / 2, 0};
    const float side = here().x < at.x ? -1.0f : 1.0f, high = at.y - here().y - 20;
    // There it is just aslant above her. While she waits for an attack that is missing she stays farther off: it doesn't leap at one who is near, and it comes out of the corner to her.
    const float away = !holds_fire || reels ? high : came.contains("CRUSHINGJUMP") ? 700 : 1000, goal = at.x + side * away, off = std::clamp(goal, it.ai->m_arena_left->x + 100, it.ai->m_arena_right->x - 100) - here().x;
    if (std::fabs(off) > 45) return {off > 0 ? kRight : kLeft};
    bool in_line = false;
    std::vector<SDL_Scancode> keys = aims_at(at, &in_line);
    keys.push_back(kMissiles);
    if (reels ? since % 6 == 0 : in_line && !holds_fire && since % 12 == 0) keys.push_back(kFires), ++fired;
    return keys;
}

const Part kParts[] = {
    {"the first seal", 1500, opens_first_seal},
    {"through the door", 700, comes_in},
    {"it comes", 900, [](uint32_t) { return !g_cutscenes.plays() && omega().ai->m_fights; }},
    {"the fight", 16000, [](uint32_t since) {
        const Omega it = omega();
        static bool broke = false, back = false, second = false;
        if (since == 0) life_of(her())->set_most(kTanks), life_of(her())->set_life(kTanks, false), came.clear(), did.clear();
        look(since), look_at_waiting(it);
        if (energy() < kLow && !grab_of(*it.own)->is_in_grab()) life_of(her())->set_life(kTanks, false), ++fills;
        if (amount("ITEM_WEAPON_MISSILE_CURRENT") < 20) dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId("ITEM_WEAPON_MISSILE_CURRENT"), 200.0f), std::puts("  more missiles");
        static bool held = false;
        const bool now = grab_of(*it.own)->is_in_grab();
        holds_of_it += now && !held, held = now;
        static bool was_green = false, is_red = false, was_lit = false;
        if (const auto& all = it.ai->m_life_colors; !all.empty()) {
            const auto& skin = it.own->way(Way::kModelUpdater)->drawn_model()->model()->m_materials[all.front().m_material];
            is_red = skin.m_mix[2][0] > skin.m_mix[2][1], was_green |= !is_red && since < 300, was_lit |= skin.m_mix[1][3] == 1;
        }
        broke |= !it.ai->m_has_shell, back |= broke && it.ai->m_has_shell, second |= it.ai->m_preset == 1;
        if (since % 300 == 0) {
            save("omega_fight_" + std::to_string(since));
            std::printf("  step %u: its life %.0f, its shell %.0f, her energy %.0f, %u missiles, %zu attacks\n", since, double(it.life->life()), double(it.ai->m_shell_life), double(energy()), fired, came.size());
        }
        if (!it.life->is_dead()) {
            press(plays_on(it, since));
            if (since == 15999)
                for (const std::string& each : kAll)
                    if (!came.contains(each)) std::printf("  it never made %s\n", each.c_str());
            return false;
        }
        press({});
        tell();
        std::printf("  dead after %u steps: %u missiles, struck at %u bites, held %u times, her energy filled up %u times\n", since, fired, strikes, holds_of_it, fills);
        check(has_all(), "it makes all its ten attacks");
        check(broke && back && second, "its shell breaks and comes back once, and it goes over to its second way to fight");
        check(did.contains("angry"), "it gets angry");
        check(was_green && is_red && was_lit, "it turns from green to red as it loses its life, and flashes as it is hurt");
        std::printf("  the longest that it waited for an attack it chose: %.2f seconds\n", double(longest));
        check(longest > 1 && overdue == 0, "it never waits for an attack past that one's time");
        check(strikes > 0 && holds_of_it > 0, "she strikes a bite back, and holds it");
        return true;
    }},
    {"it dies", 1200, [](uint32_t since) {
        const Omega it = omega();
        if (since % 60 == 0) save("omega_fight_over_" + std::to_string(since));
        if (it && since == 90) check(it.ai->m_falling.empty() && it.ai->m_light.m_count == 0, "no stalactite and no flame stays behind it");
        return !it || it.own->is_going;
    }},
    {"its DNA", 700, [](uint32_t since) {
        if (dna_taking_of(*game_entities().m_first_player.get())->m_state != CADNScannerUserComponent::State::kIdle || since < 5) return false;
        check(amount("ITEM_ADN") == 1, "she has its DNA");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on), void(&bites), void(&after_tail);
    return play(24000, 11);
}
