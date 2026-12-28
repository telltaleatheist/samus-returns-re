// The game itself, without a window, with Arachnus in Area 2 while he is rolled up: asleep in the statue's arms, as long as he can't be beaten; then, told that he may wake, his intro, his rams from wall
// to wall with Samus between them, how his ball turns as it goes, and the change to the one on his feet.
#include <cmath>
#include <set>

#include "by_keys.h"

#include "game/graphics/animation.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus_ball.h"

namespace { uint64_t now_ns = 0; }
extern "C" uint64_t SDLCALL msr_test_ticks() { return now_ns; }
extern "C" void SDLCALL msr_test_delay(uint64_t ns) { now_ns += ns; }

namespace {

constexpr float kGround = 4727;                      // the arena is from -3000 to -1000, and he sleeps at -2750

struct Ball {
    CEntity* own = nullptr;
    CArachnusBallAIComponent* ai = nullptr;
    CArachnusBallMovement* moves = nullptr;
    explicit operator bool() const { return ai && moves; }
    float x() const { return own->place.place().x; }
};

Ball ball() {
    for (const CSpawnGroupComponent* const group : groups())
        for (const CSpawnPointComponent* const each : group->m_points)
            if (CEntity* const one = each->m_last.get())
                if (auto* const ai = dynamic_cast<CArachnusBallAIComponent*>(one->way(Way::kAI))) return {one, ai, dynamic_cast<CArachnusBallMovement*>(one->way(Way::kMovement))};
    return {};
}

std::string plays(const CEntity* who) {
    const auto* const its = who ? animation_of(*who) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

void in_the_middle() { stands_at(her(), -2400, kGround); }

const Part kParts[] = {
    {"he stays asleep", 200, [](uint32_t since) {
        if (since == 0) life_of(her())->m_most = 599, in_the_middle();
        life_of(her())->set_life(599, false);
        press(since > 60 ? std::vector{kLeft} : std::vector<SDL_Scancode>{});
        if (since < 150) return false;
        const Ball it = ball();
        check(it && it.own->on, "he is there");
        if (it) check(!it.ai->m_is_awake && !it.ai->m_fights && plays(it.own) != "intro", "and stays asleep with her beside him");
        std::printf("  she stands at %.0f\n", double(here().x));
        return true;
    }},
    {"he wakes", 300, [](uint32_t since) {
        static std::string statue;
        CArachnusBallAIComponent::s_stays_asleep = false;
        const Ball it = ball();
        if (plays(thing("LE_StatueArachnus")) == "intro") statue = "intro";
        press(std::vector<SDL_Scancode>{});
        if (it.ai->m_is_awake) in_the_middle();
        if (plays(it.own) == "intro" || !it.ai->m_fights) return false;
        check(it.ai->m_is_awake && statue == "intro", "both he and the statue play the intro");
        check(it.ai->m_arena_left && it.ai->m_arena_right && it.ai->m_arena_left->x == -3000 && it.ai->m_arena_right->x == -1000, "he knows the ends of the arena");
        return true;
    }},
    {"he rams until he gets on his feet", 900, [](uint32_t since) {
        static std::set<std::string> seen;
        static int32_t rams = 0;
        static float before = 0, rolled = 0, off = 0, least = 599, left = 0, right = -9999;
        const Ball it = ball();
        if (std::fabs(here().x + 2400) > 150) in_the_middle();   // he throws her, and further on lies the Spring Ball
        const float x = it.x(), now = it.moves->m_rolled.x;
        if (since > 0 && it.own->on && std::fabs(x - before) > 0.01f) {
            // Without its sign, which is as he looks, and but for whole turns.
            const float by = std::fabs(std::remainder(std::fabs(now) - std::fabs(rolled), 6.2831853f)), other = std::fabs(std::remainder(std::fabs(now) + std::fabs(rolled), 6.2831853f)), wanted = std::fabs(std::remainder(std::fabs(x - before) / it.own->mC0, 6.2831853f));
            off = std::max(off, std::min(std::fabs(by - wanted), std::fabs(other - wanted)));
        }
        before = x, rolled = now, least = std::min(least, energy()), left = std::min(left, x), right = std::max(right, x);
        if (it.own->on) return seen.insert(plays(it.own)), rams = std::max(rams, it.ai->m_ram.m_rams), false;
        const CEntity* const other = it.ai->other();
        std::printf("  %d rams, from %.0f to %.0f, his turning off by %.3f at most, her energy down to %.0f; on his feet he plays %s at %.0f\n", rams, double(left), double(right), double(off), double(least), plays(other).c_str(), double(other->place.place().x));
        check(rams == 3 && seen.contains("attackraminit") && seen.contains("attackram"), "he rams three times");
        check(seen.contains("attackramwall") || seen.contains("attackramwallback"), "and bounces off the walls");
        check(left < -2850 && right > -1150, "from one end of the arena to the other");
        check(least < 599, "which hurts her");
        check(off < 0.01f, "his ball turns as far as it goes");
        check(other->on && (plays(other) == "mb2relax" || plays(other) == "mb2turn"), "then the one on his feet takes his place");
        return true;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s020_area2"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    if (!late && !part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() { return play(1600, 11); }
