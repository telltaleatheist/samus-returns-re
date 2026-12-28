// The game itself, without a window, with the first Metroid's ram, and all that Samus does comes from the keyboard. She is put before the passage to it and given the Morph Ball. She breaks the block in the passage with a
// missile, goes through as the ball, and the fight begins. It warns, rams her as she stands there, and takes her energy; as she runs from it and jumps, it misses. Then she stands still with little energy left until it kills
// her, and is back at the start point before the fight. She goes in again, jumps over its rams, kills it with the missiles that she fires at it, and goes out through its door, which she shoots open. The first fight is told to use the ram alone; in the second one its mines come too.
#include "alpha_by_keys.h"

#include "game/world/player_life.h"

namespace { uint64_t now_ns = 0; }                   // one step after another, without a wait
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

const Part kParts[] = {
    {"she comes to it", 400, she_comes_to_it},
    {"it rams her", 600, [](uint32_t since) {
        if (since == 0) alpha().ai->m_forced_attack = StringId("RAMMING");   // its mines may come instead; in the second fight they do
        static uint32_t warned = 0, rammed = 0;
        static float fastest = 0, before = 0;
        const Alpha it = alpha();
        const CAerialRammingAttack& ram = it.ai->m_ram;
        if (ram.m_state == State::kWarns) ++warned, before = energy();
        if (warned == 34 && !rammed) save("alpha_warns");
        if (ram.m_state == State::kRams) ++rammed, fastest = std::max(fastest, dynamic_cast<CMovementComponent*>(it.own->way(Way::kMovement))->real_speed_length);
        if (ram.m_state == State::kRams && rammed % 3 == 0) save("alpha_rams_" + std::to_string(rammed));
        if (ram.m_state == State::kGlides && ram.m_glided_for < 0.05f) save("alpha_impact");
        if (rammed == 0 || ram.m_state != State::kOver) return false;
        std::printf("  it warned for %u steps and rammed for %u, with up to %.0f a second; it took %.0f\n", warned, rammed, double(fastest), double(before - energy()));
        check(warned >= 30, "it warns for a second");
        check(rammed > 3 && fastest > 1500, "it rams, faster than it flies otherwise");
        check(before - energy() == 14, "it comes upon her and takes her energy");   // it flies on, and whether the wall behind her stops it goes by where she stood
        return true;
    }},
    {"she runs from it", 300, [](uint32_t) {
        static float before = 0;
        static bool rammed = false;
        const Alpha it = alpha();
        const State state = it.ai->m_ram.m_state;
        if (state == State::kWarns) before = energy();
        rammed |= state == State::kRams;
        if (state == State::kRams || state == State::kBrakes) press({kRight, kJumps}); else press({});
        if (!rammed || state != State::kOver) return false;
        check(energy() == before, "it misses her as she runs from under it");
        return true;
    }},
    {"it kills her", 500, [](uint32_t since) {
        press({});
        CLifeComponent& life = *life_of(her());
        if (since == 0) life.set_life(10, false);              // so that the next one is enough
        if (!life.is_dead()) return false;
        check(alpha() && alpha().ai->m_ram.m_state >= State::kRams, "it rams her until she dies of it");
        return true;
    }},
    {"she is back", 700, [](uint32_t since) {
        if (since < 60 || life_of(her())->is_dead()) {
            if (play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
            return false;
        }
        if (since < 200) return false;
        const Vector3 at = thing("ST_SG_Alpha_001")->place.place();
        check(!alpha() && std::hypot(at.x - here().x, at.y - here().y) < 60, "she is back before the fight");
        return true;
    }},
    {"the fight begins again", 400, [](uint32_t since) { return goes_in(since, "again"); }},
    {"she shoots it", 2400, [](uint32_t since) {
        static uint32_t fired = 0;
        static float last = 700;
        const Alpha it = alpha();
        if (it.life->life() != last) std::printf("  step %u: it has %.0f, she %.0f\n", since, double(it.life->life()), double(energy())), last = it.life->life();
        if (it.life->is_dead() || life_of(her())->is_dead()) {
            press({});
            check(it.life->is_dead(), "she kills it with the missiles that she fires");
            return true;
        }
        // She jumps over it as it rams. Else she stands and aims at it, in the one of eight directions that is nearest, and fires as it is there.
        const State state = it.ai->m_ram.m_state;
        const float x = it.at().x - here().x, y = it.at().y - here().y - 20, angle = std::atan2(y, x) * 180 / 3.14159265f;
        if (state == State::kRams || (state == State::kBrakes && movement().in_air)) return press({x > 0 ? kRight : kLeft, kJumps}), false;
        const int way = int(std::lround(angle / 45));
        std::vector<SDL_Scancode> keys{kFreely, kMissiles};
        if (std::abs(way) < 2) keys.push_back(kRight);
        if (std::abs(way) > 2) keys.push_back(kLeft);
        if (way > 0 && way < 4) keys.push_back(kUp);
        if (since - fired > 12 && std::fabs(angle - float(45 * way)) < 8) fired = since;
        if (since - fired < 3) keys.push_back(kFires);
        press(keys);
        return false;
    }},
    {"she goes out", 1500, [](uint32_t since) {
        press({});
        const float x = here().x;
        if (is_ignored()) return false;
        const bool shoots = door_is(CDoorLifeComponent::State::kClosed) && x > -1900 && since % 10 < 3;
        shoots ? press({kRight, kFires}) : press({kRight});
        if (x < -1250) return false;
        check(door_is(CDoorLifeComponent::State::kOpen), "she shoots its door open and goes out through it");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

}  // namespace

int main() { return play(3000, 11); }
