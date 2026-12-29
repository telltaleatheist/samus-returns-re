// The game itself, without a window, with a wallfire of Area 3 that spits balls of fire across a shaft: one a second, which flies to the other wall and bursts there, or at Samus, whom it hurts. A blow that is
// electric breaks a ball. The wallfire's armor keeps a beam off, and missiles beat it. The test holds her where it wants her, and makes up the hits.
#include <algorithm>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/sound/game_sounds.h"
#include "game/world/actor_class.h"
#include "game/world/wallfire_ball.h"
#include "game/world/wallfire_ball_ai.h"

namespace {

constexpr Vector2 kIt{8900, 9050}, kOther{7700, 8650};
constexpr float kHerSide = 8200, kAway = 9500;       // in the shaft that they spit across: before it, and high above its balls

CEntity* thing(const char* name, const Vector2& near, float within) {
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->actor_class && !one->is_going && one->actor_class->name == StringId(name) && std::hypot(one->place.place().x - near.x, one->place.place().y - near.y) < within) return one;
    return nullptr;
}
CEntity* wallfire() { return thing("wallfirefireball", kIt, 60); }
CEntity* ball() {                                    // of that one: it is as high
    for (CEntity* const one : game_entities().m_stepped.m_entities)
        if (one->actor_class && !one->is_going && one->actor_class->name == StringId("wallfirefireballprojectile") && std::fabs(one->place.place().y - kIt.y) < 60) return one;
    return nullptr;
}
std::string plays(const CEntity& who) {
    const auto* const its = dynamic_cast<const CAnimationComponent*>(who.way(Way::kAnimation));
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}
HitResult hits(CEntity& whom, uint32_t kinds, float damage) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = kinds, hit.m_by = &her();
    hit.m_contact.m_at = whom.place.place(), hit.m_contact.m_normal = {-1, 0, 0}, hit.m_contact.m_says = Contact::kAt | Contact::kNormal;
    return life_of(whom)->hit(hit);
}
void stays(float height) { her().put_at({kHerSide, height, here().z}); }

const Part kParts[] = {
    {"it spits", 400, [](uint32_t since) {
        static std::string was, played;
        static uint32_t first = 0, second = 0, over = 0, heard = 0, struck = 0;
        static float from = 0, last = 0, fast = 0;
        stays(kAway);
        CEntity* const it = wallfire();
        if (!it) return false;
        if (const std::string now = plays(*it); now != was) was = now, played += now + " ";
        CEntity* const its = ball();
        if (its && !first) first = since, from = its->place.place().x;
        if (its && over && !second) second = since;
        if (first && !over) {
            if (its && since > first) fast = (its->place.place().x - last) * 30, heard |= sounds_heard_of(StringId("generic/missile_fireloop.wav")) > 0;
            if (its) last = its->place.place().x;
            else over = since, save("bursts");
            if (since == first + 5) save("flies");
        }
        for (const char* const each : {"1", "2", "3", "4"}) struck += over && sounds_heard_of(StringId((std::string("actors/wallfire/wallfire_firehit_0") + each + ".wav").c_str()));
        if (!second || !over) return false;
        std::printf("  %s; the first at %u from %.0f, by %.0f a second to %.0f, over at %u, the next at %u\n", played.c_str(), first, double(from), double(fast), double(last), over, second);
        check(played.find("attackshotpreparation attackshot relaxopen attackshotpreparation") != std::string::npos, "it smokes, spits, and stays open");
        check(second - first > 28 && second - first < 32, "a ball each second");
        check(fast < -1190 && fast > -1210 && from > 8600, "that flies straight out of its mouth, as fast as its file has it");
        check(last < 7900 && last > 7700, "and ends at the wall over there");
        check(heard, "it is heard to burn");
        check(struck, "and to hit the wall, by the wallfire's script");
        return true;
    }},
    {"it hurts her", 300, [](uint32_t since) {
        static float before = 0;
        static bool there = false;
        if (!since) life_of(her())->set_most(499), life_of(her())->set_life(499, false), before = energy();
        stays(kIt.y - 80);
        there |= ball() != nullptr;
        if (energy() >= before) return false;
        save("hurts");
        std::printf("  %.0f, by a ball: %d\n", double(before - energy()), there);
        check(there && before - energy() == attack_damage("fDamageWallFireBall"), "a ball that meets her takes what it should of her, and is gone");
        check(!ball(), "and it is over then");
        return true;
    }},
    {"a ball is hit", 200, [](uint32_t since) {
        stays(kAway);
        CEntity* const its = since > 40 ? ball() : nullptr;
        if (!its || std::fabs(its->place.place().x - kHerSide) > 150) return false;
        const HitResult beam = hits(*its, kPowerBeam, 1);
        check(!life_of(*its)->is_dead() && !its->is_going, "a beam flies through a ball");
        const HitResult blow = hits(*its, kElectricMelee, 1);
        std::printf("  a beam: %d, an electric blow: %d\n", int(beam), int(blow));
        check(life_of(*its)->is_dead() || its->is_going, "an electric blow breaks it");
        return true;
    }},
    {"its armor", 100, [](uint32_t) {
        stays(kAway);
        CEntity* const it = wallfire();
        const float life = life_of(*it)->life();
        check(hits(*it, kPowerBeam, 20) == HitResult::kNoHarm && life_of(*it)->life() == life, "its armor keeps a beam off");
        check(hits(*it, kMissile, 20) == HitResult::kHurt && life_of(*it)->life() < life, "and a missile not");
        return true;
    }},
    {"it dies", 400, [](uint32_t since) {
        static int shots = 0;
        static uint32_t dead = 0;
        stays(kAway);
        CEntity* const it = wallfire();
        if (it && !dead && since % 3 == 0) ++shots, hits(*it, kMissile, 60);
        if (it && !dead && life_of(*it)->is_dead()) dead = since;
        if (dead && since == dead + 6) save("dies");
        if (it || since < dead + 60) return false;
        std::printf("  %d missiles\n", shots);
        check(dead && !ball(), "missiles beat it, and no ball comes any more");
        check(thing("wallfirefireball", kOther, 60), "the one across from it is still there");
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
        game.ask_for_scenario(String("c10_samus"), String("s036_area3c"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    if (frame - began >= part.most) {
        check(false, std::string(part.name) + ": it takes too long");
        now = parts.size();
        return;
    }
    if (!part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(1700, 15);
}
