// The game itself, without a window, with the Diggernaut of Area 7 in its last stage. Its two arms are gone. Stunned, it hangs in the middle, the camera goes to it, and the ring around its head turns by a sixth at a time and rests. As the
// Spider Ball Samus goes round with that, and lays bombs at its three contacts: they are drawn in and take a contact when one of the small ring's stands behind it. She stops after the first: the machine gets up again, and the contact stays
// lost. The next times she takes the others, and it dies. The argument is what the random numbers begin with, moves when she comes and when she lays a bomb, and says which arm goes first.
#include "diggernaut_ring_in_play.h"

namespace {

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"the fight begins", 120, [](uint32_t since) {
        if (since == 0) script::call("Game.SetItemAmount", {"Samus", "ITEM_SPIDER_BALL", 1.0f});
        return machine().ai->m_no_attacks = true, machine().ai->m_fights && fight_camera();
    }},
    {"it is stunned", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "ring_stunned_1"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 600, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "ring_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"in the last stage", 3000, [](uint32_t since) {
        const Machine it = machine();
        static bool down = false;
        keeps_her_well();
        if (since == 0) stands_at(her(), it.at().x + 700, kGround), hits(it, kMissile, "head", 1e5f);
        down |= it.ai->is_stunned();
        look_at(it, since);
        if (since % 60 == 0 && since < 900) save("ring_first_" + std::to_string(since));
        if (it.ai->is_stunned() && it.ai->m_ring.m_camera_began && its_camera()) bombs_at_ring(it, since, 2);
        else press(kNone);
        if (!down || it.ai->is_stunned() || !begins(plays(*it.own), "relax") || since % 8 || its_camera()) return false;
        const DiggernautRing& ring = it.ai->m_ring;
        std::printf("  up again after %u steps: %u bombs drawn in, %d and %d contacts left\n", since, seen.drawn, left_of(ring.m_small), left_of(ring.m_big));
        check(seen.camera && seen.close, "stunned without arms, it has a camera of its own until it gets up, which goes near while she is on the ring");
        check(seen.rides, "as the Spider Ball she goes round with the ring");
        check(seen.rests && seen.marks, "the ring turns and rests, and its contacts are marked");
        check(seen.drawn > 0 && seen.goes_round, "her bombs are drawn in at a contact, and go round with it");
        check(seen.lost == 1 && left_of(ring.m_small) == 2 && left_of(ring.m_big) == 2, "one that goes off there takes the contact, and the small ring's behind it");
        check(it.ai->m_last_stuns == 1 && it.ai->m_preset == 2 && !it.life->is_dead() && it.ai->m_fights, "it gets up again, and the fight goes on");
        return true;
    }},
    {"and once more", 4000, [](uint32_t since) {
        const Machine it = machine();
        static bool same = false;
        static uint32_t died = 0;
        static float stood_at = 0;
        if (!it) return check(false, "it is there"), true;
        if (since == 0) seen = {}, stands_at(her(), it.at().x + 700, kGround), keeps_her_well(), hits(it, kMissile, "head", 1e5f);
        const DiggernautRing& ring = it.ai->m_ring;
        look_at(it, since);
        if (since == 100) same = it.ai->is_stunned() && left_of(ring.m_small) == 2 && left_of(ring.m_big) == 2;
        if (!died && since % 60 == 0 && since < 900) save("ring_second_" + std::to_string(since));
        if (it.ai->is_stunned() && ring.m_camera_began && its_camera() && !it.life->is_dead()) bombs_at_ring(it, since, 0);
        else press(kNone);
        if (!died && !it.ai->is_stunned() && begins(plays(*it.own), "relax") && since > 300) hits(it, kMissile, "head", 1e5f);   // she was too slow
        if (!died && it.life->is_dead()) {
            died = since, stood_at = ring.m_angle;
            save("ring_dies");
            std::printf("  it dies after %u steps, %u bombs drawn in: %s\n", since, seen.drawn, plays(*it.own));
            check(same, "stunned again, what it lost is still gone");
            check(left_of(ring.m_small) == 0 && left_of(ring.m_big) == 0 && seen.lost == 2, "with the last contact it dies");
        }
        if (!died || since < died + 240) return false;
        save("ring_after");
        check(it.life->is_dead() && g_cutscenes.plays() && ring.m_angle == stood_at, "its ring stands still, and its last scene plays");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 13500;
const int kChecks = 21;

}  // namespace
