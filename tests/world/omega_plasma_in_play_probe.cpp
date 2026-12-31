// The game itself, without a window: how the Omega Metroid of Area 7 attacks Samus with its plasma: it leaps back, and a stream or a blast along the ground hits her from far off; in its second way to fight an
// arc comes from above or from below too. The Screw Attack keeps none of it off. Where the plasma meets the arena's wall there is a glow, until it ends. At the end of its arena, with her beyond it, it uses its
// plasma after two seconds, when its other attacks stop. The argument is what the random numbers begin with, and moves when she comes and where she stands.
#include "omega_attacks_in_play.h"
#include "material_colors.h"

#include "game/graphics/held_effect.h"
#include "game/world/fx_component.h"
#include "game/world/gun_component.h"

namespace {

bool is_plasma(const CAttack* attack) { return attack && std::string(attack->name().c_str()).starts_with("PLASMA"); }

// Where its plasma meets the level.
struct Glow {
    uint32_t steps = 0;
    float least = 1e9f, most = -1e9f;
    bool stays = false;                              // while it fires nothing
    bool on = false;                                 // now, as the plasma comes out
} glow;
void look_at_glow() {
    const Omega it = omega();
    const auto* const effects = dynamic_cast<CFXComponent*>(it.own->way(Way::kFX));
    const HeldEffect* const its = const_cast<CFXComponent*>(effects)->effect(StringId("plasmablasthit"));
    const bool on = its && its->m_object.m_on && its->m_object.m_place.place().x != 0;
    if (on && is_plasma(attacks_with(it))) ++glow.steps, glow.least = std::min(glow.least, its->m_object.m_place.place().x), glow.most = std::max(glow.most, its->m_object.m_place.place().x);
    glow.on = on;
    glow.stays = on && !is_plasma(attacks_with(it));
}

// Its hide, which begins to glow before the plasma comes and is as it was some time after.
struct Hide {
    float least = 2, most = -1;
    uint32_t glows = 0, warned = 10000;              // for how many steps; the least that it did when the plasma came
    bool fired = false;
} hide;
void look_at_hide() {
    const Omega it = omega();
    const auto color = color_of(*it.own, "MP_OmegaMtl00_00");
    if (!color) return;
    hide.least = std::min(hide.least, (*color)[3]), hide.most = std::max(hide.most, (*color)[3]);
    hide.glows = (*color)[3] > hide.least ? hide.glows + 1 : 0;
    if (glow.on && !hide.fired) {
        std::printf("  the plasma after %u steps of glow, at %.2f %.2f %.2f %.2f\n", hide.glows, double((*color)[0]), double((*color)[1]), double((*color)[2]), double((*color)[3]));
        hide.warned = std::min(hide.warned, hide.glows);
    }
    hide.fired = glow.on;
}

const Part kParts[] = {
    {"the first seal", 1500, opens_first_seal},
    {"through the door", 700, comes_in},
    {"it comes", 900, [](uint32_t) { return !g_cutscenes.plays() && omega().ai->m_fights; }},
    {"stream and blast", 9000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins(), without_stalactites(it);
        look(since), look_at_glow(), look_at_hide();
        if (stands(it) && since % 40 == 0) puts_before(it, 420 + 5 * float(first_number));
        if (!stands(it) || came["PLASMASTREAM"].hit == 0 || came["PLASMAFRONT"].hit == 0) return false;
        tell();
        check(did["attackplasmastreamloop"] > 0 && did["attackplasmafront"] > 0, "its stream and its blast along the ground hit her");
        check(did["attackplasmastreamjumpback3"] + did["attackplasmastreamjumpback2"] + did["attackplasmastreamjumpback1"] > 0, "it leaps back from her first");
        std::printf("  a glow for %u steps, from %.0f to %.0f\n", glow.steps, double(glow.least), double(glow.most));
        check(glow.steps > 20 && !glow.stays, "where its plasma meets the arena there is a glow, and it ends with it");
        check(hide.least == 0 && hide.most == 1 && hide.warned > 15 && hide.warned < 10000, "its hide glows before the plasma comes");
        return true;
    }},
    {"the arc", 9000, [](uint32_t since) {
        const Omega it = omega();
        if (since == 0) begins(), it.life->set_life(it.life->m_most * 0.6f, false);
        look(since);
        if (stands(it) && since % 40 == 0) puts_before(it, 800 + 5 * float(first_number));
        if (!stands(it) || did["attackplasmaarcup2down"] == 0 || did["attackplasmaarcdown2up"] == 0 || came["PLASMAARC"].hit == 0) return false;
        tell();
        check(true, "in its second way to fight its arc comes from above and from below, and hits her");
        return true;
    }},
    {"with the Screw Attack", 9000, [](uint32_t since) {
        const Omega it = omega();
        static float had = 0;
        static std::set<std::string> through;
        auto& gun = *dynamic_cast<CSamusGunComponent*>(her().way(Way::kGun));
        if (since == 0) begins(), dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId("ITEM_SCREW_ATTACK"), 1.0f), had = energy();
        static bool screwed = false;
        const CAttack* const now = attacks_with(it);
        if (energy() < had && screwed && is_plasma(now) && std::fabs(here().x - it.at().x) > 400) {
            std::printf("  through the Screw Attack: %s at %.0f, she at %.0f, %.0f of her energy\n", plays(*it.own), double(it.at().x), double(here().x), double(had - energy()));
            through.insert(now->name().c_str());
        }
        had = energy(), screwed = gun.has_screw();
        look(since);
        // She runs and jumps at it, so that she is in her spin as the plasma comes.
        static uint32_t begun = 0;
        static std::string action;
        if (action != plays(*it.own)) action = plays(*it.own), begun = since;
        const uint32_t past = since - begun;
        const SDL_Scancode way = it.at().x > here().x ? kRight : kLeft;
        const uint32_t jumps = action == "attackplasmafront" ? 44 : action == "attackplasmastreaminit" ? 38 : action == "attackplasmaarcup2down" ? 84 : action == "attackplasmaarcdown2up" ? 60 : 0;
        press(!jumps || past + 14 < jumps ? std::vector<SDL_Scancode>{} : past < jumps ? std::vector{way} : past < jumps + 20 ? std::vector{way, kJumps} : std::vector<SDL_Scancode>{});
        if (energy() < kEnergy / 2) life_of(her())->set_life(kEnergy, false), had = kEnergy;
        if (stands(it) && since % 40 == 0) puts_before(it, 420);
        if (through.size() < 2 || !stands(it)) return false;
        press({});
        check(true, "its plasma goes through the Screw Attack");
        return true;
    }},
    {"at the end", 6000, [](uint32_t since) {
        // In the corner, where she can't be pushed away from it.
        const Omega it = omega();
        static int32_t plasma = 0, others = 0;
        static const CAttack* last = nullptr;
        if (since == 0) begins(), it.own->put_at({-1400, it.at().y, it.at().z});
        if (since == 1) stands_at(her(), -1850, kFloor);
        const float at_end = it.ai->m_at_end_for;
        look(since);
        const CAttack* const now = attacks_with(it);
        if (now && now != last && at_end > 2) {
            ++(is_plasma(now) ? plasma : others);
            std::printf("  %s after %.1f seconds there\n", now->name().c_str(), double(at_end));
        }
        last = now;
        // Back into the corner, once that is over.
        if (stands(it) && at_end == 0 && since > 1 && since % 200 == 0) it.own->put_at({-1400, it.at().y, it.at().z}), stands_at(her(), -1850, kFloor);
        if (energy() < kEnergy / 2) life_of(her())->set_life(kEnergy, false);
        if (plasma < 3 || !stands(it)) return false;
        check(others == 0, "at the end of its arena, with her beyond it, it uses its plasma and nothing else after two seconds");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main(int count, char** words) {
    if (count > 1) first_number = uint32_t(std::strtoul(words[1], nullptr, 10));
    void(&alpha), void(&fight_is_on);
    return play(30000, 10);
}
