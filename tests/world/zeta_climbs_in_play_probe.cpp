// The game itself, without a window: how the first Zeta Metroid of Area 4 moves, and what the Grapple Beam does to it. Left alone it runs from Samus to a wall, up it and onto the ceiling, and along that to
// her; when she leaves its arena it comes down again and waits at the end that is farther from her. Up there, as it is exhausted, she takes hold of it: lets go too early, pulls too long and not enough, and
// pulls it down. It falls, lies stunned and gets up. On a wall it turns round before it climbs down.
// That it is exhausted the test says, and that it makes no attacks. Nothing hurts Samus here.
#include "zeta_in_play.h"

#include <cstring>

#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/inventory_component.h"

namespace {

using Surface = CZetaMovement::Surface;
using Grapple = CZetaAIComponent::Grapple;

const char* plays(const CEntity& one) {
    const Action* const action = animation_of(one)->action_in("FullBody");
    return action ? action->name.c_str() : "";
}

// What it did since the last part, each once.
std::vector<std::string> did;
void look(uint32_t since) {
    const Zeta it = zeta();
    if (!did.empty() && did.back() == plays(*it.own)) return;
    did.emplace_back(plays(*it.own));
    std::printf("  %u: %s at %.0f %.0f, she %s at %.0f\n", since, did.back().c_str(), double(it.at().x), double(it.at().y), plays(her()), double(here().x));
}
bool did_in_order(std::initializer_list<const char*> names) {
    auto at = did.begin();
    for (const char* const each : names)
        if (at = std::find(at, did.end(), std::string(each)); at == did.end()) return false;
    return true;
}
bool is_level(float a, float b, float by) { return std::fabs(a - b) <= by; }
const Bounds2& arena() { return zeta().ai->m_arena; }

constexpr float kOutside = -8843;                    // to the right of its arena, before the door

// Below its point for the beam, once it is exhausted: she aims up there.
bool comes_under(uint32_t since) {
    const Zeta it = zeta();
    if (since == 0) start_action(*it.own, "exhausted");
    if (since == 3) stands_at(her(), dynamic_cast<CCollisionComponent*>(it.own->way(Way::kCollision))->find(StringId("GrapplePoint"))->m_place.rows[0][3], 3950);
    if (since >= 3) press(since < 40 ? std::vector{kFreely, kUp} : std::vector{kFreely, kUp, kFires});
    return it.ai->m_grapple == Grapple::kIsPulled;
}

const Part kParts[] = {
    {"in", 1500, [](uint32_t since) {
        press(since % 40 == 30 ? std::vector{kLeft, kFires} : std::vector{kLeft});
        const Zeta it = zeta();
        if (it) press({});
        if (!it || !it.ai->m_fights) return false;
        dynamic_cast<CInventoryComponent*>(her().way(Way::kInventory))->set(StringId("ITEM_WEAPON_GRAPPLE_BEAM"), 1);
        life_of(her())->m_cannot_be_hurt = true;
        keep_from_attacks(it);
        return true;
    }},
    {"up to the ceiling", 400, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t wall = 0;
        static Vector3 before;
        if (since == 0) before = it.at();
        look(since);
        if (since == 100) check(it.moves->surface == Surface::kFloor && std::fabs(it.at().x - before.x) < 5, "without an attack it stands, for four seconds");
        if (since == 115) it.ai->mean(CZetaAIComponent::Means::kToCeiling);   // or it may stay on the wall first, for good as it attacks nobody
        if (!wall && it.moves->surface == Surface::kWall) {
            wall = since;
            save("zeta_on_wall");
            check(did_in_order({"turn2run", "runground2wall"}) && it.at().x > before.x && here().x < before.x && since > 115 && since < 160, "then it turns from her and runs up the wall behind it");
        }
        if (wall && since == wall + 5) save("zeta_up_wall");
        if (it.moves->surface != Surface::kCeiling || std::strcmp(plays(*it.own), "relaxceilingright") != 0 || since % 10) return false;
        it.ai->mean(CZetaAIComponent::Means::kUsual);
        save("zeta_on_ceiling");
        check(did_in_order({"runwall2ceiling", "runceiling"}) && is_level(it.at().y, arena().most.y - 101, 5) && it.at().x < arena().most.x - 600 && it.at().x > arena().least.x + 600, "and along the ceiling to a place there");
        return true;
    }},
    {"down again", 500, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) did.clear(), stands_at(her(), kOutside, 3950);
        look(since);
        if (since < 150) return false;
        check(did_in_order({"runceiling", "runceiling2wall", "runwall2ground", "run", "relax"}), "she is gone: down by the wall that is farther from her");
        check(!it.ai->m_fights && it.moves->surface == Surface::kFloor && is_level(it.at().x, arena().least.x + 600, 30) && it.moves->look.x == 1, "and waits near that end, and looks to her");
        return true;
    }},
    {"up again", 500, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) did.clear(), stands_at(her(), -10075, 3950);
        it.ai->mean(CZetaAIComponent::Means::kToCeiling);
        look(since);
        return it.moves->surface == Surface::kCeiling && std::strncmp(plays(*it.own), "relaxceiling", 12) == 0;
    }},
    {"she takes hold", 120, [](uint32_t since) {
        if (since == 0) did.clear();
        look(since);
        return comes_under(since);
    }},
    {"she lets go", 200, [](uint32_t since) {
        const Zeta it = zeta();
        look(since);
        press(since < 12 ? std::vector{kFreely, kUp, kFires} : std::vector<SDL_Scancode>{});
        if (since == 10) save("zeta_held"), check(it.ai->is_grappled() && did_in_order({"yankinit", "yank"}), "the beam holds it, and it holds against that");
        if (it.ai->m_grapple != Grapple::kFree || !it.ai->m_fires_up) {
            if (it.ai->m_grapple != Grapple::kFree || since < 20) return false;
            save("zeta_let_go");
            check(did_in_order({"exhaustedfirearcinit"}) && did.back() == "exhaustedfirearcend" && it.moves->surface == Surface::kCeiling && since > 100 && since < 110, "let go it stays, and is exhausted for three seconds more");
            return true;
        }
        return false;
    }},
    {"it rests", 200, [](uint32_t since) { look(since); return std::strncmp(plays(*zeta().own), "relaxceiling", 12) == 0; }},
    {"she takes hold once more", 120, [](uint32_t since) {
        if (since == 0) did.clear();
        look(since);
        return comes_under(since);
    }},
    {"it breaks away", 200, [](uint32_t since) {
        const Zeta it = zeta();
        look(since);
        if (it.ai->m_grapple == Grapple::kIsPulled) press(it.ai->m_dragged_for < 0.25f ? std::vector{kFreely, kFires, kDown} : std::vector{kFreely, kUp, kFires});
        else press({});
        if (it.ai->is_grappled() || did.back() != "yankbreak") return false;
        save("zeta_breaks_away");
        check(did_in_order({"yankdrag", "yankbreak"}) && it.moves->surface == Surface::kCeiling, "she pulls, and then not: it breaks away");
        return true;
    }},
    {"it rests again", 200, [](uint32_t since) { look(since); return std::strncmp(plays(*zeta().own), "relaxceiling", 12) == 0; }},
    {"and once more", 120, [](uint32_t since) {
        if (since == 0) did.clear();
        look(since);
        return comes_under(since);
    }},
    {"she pulls it down", 300, [](uint32_t since) {
        const Zeta it = zeta();
        static uint32_t fell = 0, lay = 0, up = 0;
        it.ai->m_values.set(CAIComponent::section(), StringId("fGroundToCeilProb"), 0.0f);   // from the ground not straight on to the ceiling
        look(since);
        press(it.ai->m_grapple == Grapple::kIsPulled ? std::vector{kFreely, kFires, kDown} : std::vector<SDL_Scancode>{});
        if (since == 25) save("zeta_pulled");
        if (!fell && it.ai->m_grapple == Grapple::kFalls) fell = since, check(did_in_order({"yankinit", "yank", "yankdrag", "yankfallinit"}), "she pulls it off the ceiling");
        if (fell && since == fell + 4) save("zeta_falls");
        if (!lay && it.ai->m_grapple == Grapple::kLies) {
            lay = since;
            check(did_in_order({"yankfall"}) && it.moves->surface == Surface::kFloor && is_level(it.at().y, arena().least.y + 100, 10), "it falls to the ground");
        }
        if (lay && since == lay + 20) save("zeta_stunned");
        if (!up && lay && !it.ai->is_grappled()) up = since, check(since - lay >= 90 && since - lay <= 92, "and lies stunned for three seconds");
        if (up && since == up + 30) save("zeta_gets_up");
        if (!up || std::strcmp(plays(*it.own), "relax") != 0) return false;
        check(did_in_order({"attackrecoveryleft"}) || did_in_order({"attackrecoveryright"}) || did_in_order({"attackrecoveryleftback"}) || did_in_order({"attackrecoveryrightback"}), "then it gets up");
        return true;
    }},
    {"on a wall", 700, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) did.clear();
        look(since);
        if (it.moves->surface != Surface::kWall || std::strcmp(plays(*it.own), "relaxwallup") != 0) return false;
        check(it.moves->on_wall() == CZetaMovement::OnWall::kUpright && (is_level(it.at().x, arena().least.x + 101, 5) || is_level(it.at().x, arena().most.x - 101, 5)), "now it stays on the wall, with its head up");
        save("zeta_stays_on_wall");
        return true;
    }},
    {"off it", 300, [](uint32_t since) {
        const Zeta it = zeta();
        if (since == 0) did.clear(), stands_at(her(), kOutside, 3950);
        look(since);
        if (did.back() == "turnwallupdown" && did.size() < 3 && since % 5 == 0) save("zeta_turns_" + std::to_string(since));
        if (it.moves->surface != Surface::kFloor || std::strcmp(plays(*it.own), "relax") != 0) return false;
        check(did_in_order({"turnwallupdown", "runwall2ground"}) && is_level(it.at().y, arena().least.y + 100, 10), "she is gone: it turns its head down, and leaves the wall");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() {
    void(&alpha), void(&fight_is_on), void(&its_door_is);   // of the other tests
    return play(6000, 15);
}
