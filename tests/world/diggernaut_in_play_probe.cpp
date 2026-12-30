// The game itself, without a window, with the Diggernaut of Area 7. Samus shoots its door open and walks in, and the scene in which it comes plays to its end. Only missiles, the Plasma Beam and beams with the weapon boost
// count, and not at its drills. Once its head's life is used up it goes down and lies stunned, with the drills of its arms on the floor; she is too slow, and it gets up again. The next time she rolls into a drill and lays bombs: it
// loses that arm, and the next stage begins. Then it loses the other one, and in the last stage it is stunned and gets up again: `diggernaut_ring_in_play` has the bombs there. It is kept from attacking, which `diggernaut_drills_in_play` has. The argument is what the random numbers begin with, moves when she comes, and says which
// arm goes first.
#include "diggernaut_in_play.h"

namespace {

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"the fight begins", 120, [](uint32_t) {
        const Machine it = machine();
        it.ai->m_no_attacks = true;
        if (!it.ai->m_fights || !fight_camera()) return false;
        check(its_door_is(Door::kClosed) && fight_camera()->boss() == it.own, "the fight is on: the door behind her is shut, and the camera is the fight's");
        const CEntity* const item = thing("LE_PowerUp_Powerbomb");
        check(it.ai->own()->m_presets == 3 && it.ai->m_preset == 0 && !it.ai->is_stunned() && (!item || !item->on), "it is in the first of three stages, and the Power Bomb behind it is hidden");
        return true;
    }},
    {"what counts", 60, [](uint32_t since) {
        const Machine it = machine();
        keeps_her_well();
        if (since == 0) {
            hits(it, kMissile, "head", 0);
            check(it.ai->m_head_life == it.ai->settings().head_life(0), "its head begins with the life of the first stage");
            const Took missile = hits(it, kMissile, "head"), super = hits(it, game::kSuperMissile, "head"), plasma = hits(it, kPlasmaBeam, "head"), charged = hits(it, kPlasmaBeam | kChargeBeam, "head"),
                       boosted = hits(it, kPlasmaBeam | kWeaponBoost, "head");
            std::printf("  a missile takes %.1f, a Super Missile %.1f, a Plasma Beam %.1f, charged %.1f, boosted %.1f\n", double(missile.head), double(super.head), double(plasma.head), double(charged.head), double(boosted.head));
            check(missile.head > 0 && super.head > 0 && plasma.head > 0 && charged.head > 0 && boosted.head > 0 && missile.result == HitResult::kHurt, "missiles and the Plasma Beam wear its head, each by its own factor");
            check(missile.life + super.life + plasma.life == 0, "and take none of the machine's own life");
            const Took power = hits(it, kPowerBeam, "head"), ice = hits(it, kIceBeam, "head"), wave = hits(it, kWaveBeam, "head"), screw = hits(it, kSpinAttack, "head"), bomb = hits(it, kBomb, "head");
            check(power.head + ice.head + wave.head + screw.head + bomb.head == 0 && ice.result == HitResult::kCannotBeHurt, "other beams, the Screw Attack and a bomb do nothing");
            const Took left = hits(it, kMissile, "drillleft"), right = hits(it, kMissile, "drillright");
            check(left.head + right.head == 0 && left.result == HitResult::kCannotBeHurt, "nor does a missile at its drills");
            save("diggernaut_whole");
        }
        return since == 30;
    }},
    {"she shoots", 1500, [](uint32_t since) {
        // Its head can be touched only while its laser turns: as it is kept from attacking, that attack's action is started here.
        constexpr uint32_t kEach = 80, kShots = 18, kStands = 3;
        const Machine it = machine();
        keeps_her_well();
        static float before = 0;
        static uint32_t in_vain = 0, in = 0, weak = 0, beams = 0;
        const uint32_t step = since % kEach, shot = since / kEach;
        const bool open = shot >= kStands, beam = shot >= 9;
        if (step == 0) it.ai->m_head_life = before = 2000;
        if (since == 12 * kEach) script::call("Game.OnPrimaryGunsPropertiesChanged");   // as an item's script does: until now it was the Power Beam
        if (open && !begins(plays(*it.own), "attackrotatinglaserstage1")) start_action(*it.own, "attackrotatinglaserstage1");
        if (step < 43) stands_at(her(), it.at().x + 380 + 20 * float(shot % 6) + 7 * float(first_number), kGround);
        std::vector<SDL_Scancode> keys{kFreely, kLeft, kUp};
        if (!beam) keys.push_back(kMissiles);
        if (step == 41) keys.push_back(kFires);
        press(step < 3 ? kNone : keys);
        const bool hurt = it.ai->m_head_life < before;
        static bool shown = false;
        if (hurt && !std::exchange(shown, true)) save("diggernaut_hit"), std::printf("  she at %.0f %.0f: %.0f less\n", double(here().x), double(here().y), double(before - it.ai->m_head_life));
        if (step == kEach - 1) (!open ? in_vain : shot >= 12 ? beams : beam ? weak : in) += hurt;
        if (since < kEach * kShots - 1) return false;
        press(kNone);
        std::printf("  %u of 3 missiles while it stands, %u of 6 while its laser turns, %u of 3 shots of the Power Beam, %u of 6 of the Plasma Beam\n", in_vain, in, weak, beams);
        check(in_vain == 0 && in > 2, "a missile that she fires wears its head while its laser turns, and flies through it before that");
        check(weak == 0 && beams > 2, "and so does a shot of her Plasma Beam, but none of the Power Beam");
        start_action(*it.own, "relax");
        return true;
    }},
    {"it is stunned", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "diggernaut_stunned"); }},
    {"she is too slow", 1200, [](uint32_t since) {
        const Machine it = machine();
        static bool seen = false;
        static float lay = 0;
        keeps_her_well();
        if (since == 5) {
            const Took missile = hits(it, kMissile, "head");
            check(missile.head == 0 && missile.result == HitResult::kCannotBeHurt, "stunned, nothing hurts its head");
        }
        if (it.ai->is_stunned()) return lay = it.ai->m_stunned_for, false;
        seen |= begins(plays(*it.own), "stunend");
        if (!begins(plays(*it.own), "relax")) return false;
        std::printf("  it lay for %.1f seconds\n", double(lay));
        check(seen && it.ai->m_preset == 0 && !it.ai->m_lost_left && !it.ai->m_lost_right, "it gets up again, with both arms and still in the first stage");
        check(it.ai->m_head_life == it.ai->settings().head_life_again(0) && it.ai->m_head_life < it.ai->settings().head_life(0), "and its head has less life than at first");
        return true;
    }},
    {"it is stunned again", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "diggernaut_stunned_again"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 600, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "diggernaut_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"in the last stage", 1500, [](uint32_t since) {
        const Machine it = machine();
        static bool down = false, up = false;
        keeps_her_well();
        if (since == 0) stands_at(her(), it.at().x + 700, kGround), hits(it, kMissile, "head", 1e5f);
        if (it.ai->is_stunned() && since == 150) down = begins(plays(*it.own), "finalstun"), save("diggernaut_stunned_3");
        if (since < 150 || it.ai->is_stunned()) return false;
        up |= begins(plays(*it.own), "finalstunend");
        if (!begins(plays(*it.own), "relax") || !fight_camera()) return false;   // the camera for its stun ends a step later
        check(down && up && it.ai->m_last_stuns == 1 && it.ai->m_preset == 2 && !it.life->is_dead(), "without arms it is stunned too, and gets up again");
        check(it.ai->m_fights && fight_camera(), "and the fight goes on");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 9500;
const int kChecks = 27;

}  // namespace
