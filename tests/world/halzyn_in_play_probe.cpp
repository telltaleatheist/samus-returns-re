// The game itself, without a window, with a halzyn of Area 3. It flies to and fro along its path, over Samus when she comes under it, stomps down and hurts her, and goes back up. Its arms keep a beam off, its
// body doesn't, and missiles beat it. Told to, it stomps upward too. The test puts her where it is, keeps other creatures away, and makes up the hits.
#include <algorithm>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_nodes.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/halzyn_ai.h"

namespace {

constexpr Vector2 kMade{-1610, 14600};               // where its point is

struct Halzyn {
    CEntity* own = nullptr;
    CHalzynAIComponent* ai = nullptr;
    CAIAttackComponent* attacks = nullptr;
    const CEnemyMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && moves && life; }
    Vector3 at() const { return own->place.place(); }
};
std::string plays(const CEntity* who) {
    const auto* const its = who ? dynamic_cast<const CAnimationComponent*>(who->way(Way::kAnimation)) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

Halzyn halzyn() {                                    // the nearest to that point
    CEntity* found = nullptr;
    const auto far = [](const CEntity& of) { return std::hypot(of.place.place().x - kMade.x, of.place.place().y - kMade.y); };
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one->actor_class && one->actor_class->name == StringId("halzyn") && (!found || far(*one) < far(*found))) found = one;
    if (!found || far(*found) > 2500) return {};
    return {found, dynamic_cast<CHalzynAIComponent*>(found->way(Way::kAI)), dynamic_cast<CAIAttackComponent*>(found->way(Way::kAIAttack)), dynamic_cast<const CEnemyMovement*>(found->way(Way::kEnemyMovement)),
            dynamic_cast<CLifeComponent*>(found->way(Way::kLife))};
}

HitResult hits(const Halzyn& it, uint32_t kinds, const char* kind) {
    auto& colliders = dynamic_cast<CCollisionComponent&>(*it.own->way(Way::kCollision));
    Hit hit;
    hit.m_damage = 20, hit.m_kinds = kinds, hit.m_by = &her();
    for (const ColliderRow& row : colliders.m_rows) if (row.m_kind == StringId(kind)) hit.m_touched = row.m_collider.get();
    if (!hit.m_touched) check(false, std::string("it has its ") + kind);
    return it.life->hit(hit);
}
void keep_others_away() {
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one != halzyn().own && one != &her() && life_of(*one) && std::hypot(one->place.place().x - kMade.x, one->place.place().y - kMade.y) < 2500) one->put_at({-6000, 20000, 0});
}

const Part kParts[] = {
    {"it flies", 900, [](uint32_t since) {
        static uint32_t turns = 0;
        static float least = 1e9f, most = -1e9f, off = 0, went = 0;
        keep_others_away();
        const Halzyn it = halzyn();
        if (since < 100) her().put_at({-1100, 14900, here().z});   // it sleeps until she is near
        else stands_at(her(), -597, 14400);
        if (!it || since < 110) return since == 899;
        least = std::min(least, it.at().x), most = std::max(most, it.at().x), off = std::max(off, std::fabs(it.at().y - kMade.y));
        if (const float now = it.moves->real_speed.x; std::fabs(now) > 200 && now * went <= 0) went = now, ++turns;
        if (since == 120) save("flies");
        if (turns < 4) return false;
        std::printf("  between %.0f and %.0f, at most %.1f off its height, and it turned %u times in %u steps\n", double(least), double(most), double(off), turns - 1, since);
        check(most - least > 1700 && off < 1, "with her past its path it flies along all that, to and fro");
        return true;
    }},
    {"it stomps", 900, [](uint32_t since) {
        static std::string was, played;
        static float before = 0, highest = 0, fastest = 0, at_ground = 0;
        static uint32_t hurt = 0;
        keep_others_away();
        const Halzyn it = halzyn();
        if (since == 0) life_of(her())->set_most(499), life_of(her())->set_life(499, false), before = energy();
        if (hurt) her().put_at({-1100, 14900, here().z});   // out of its reach, over it
        else stands_at(her(), -1700, 14400);
        if (const std::string now = plays(it.own); now != was) was = now, played += now + " ", std::printf("  %u: at %.0f %.0f it plays \"%s\"\n", since, double(it.at().x), double(it.at().y), was.c_str());
        if (!hurt) highest = std::max(highest, it.at().y), fastest = std::min(fastest, it.moves->real_speed.y);
        if (it.attacks->m_attack && !hurt && since % 3 == 0) save("stomp_" + std::to_string(since));
        if (!hurt && energy() < before) hurt = since, at_ground = it.at().y, std::printf("  %u: it hurts her for %.0f\n", since, double(before - energy()));
        if (!hurt || since < hurt + 60 || it.attacks->m_attack || std::fabs(it.at().y - kMade.y) > 5) return false;
        std::printf("  it rose to %.0f, came down with %.0f a second, hurt her at %.0f, and was up again after %u steps\n", double(highest), double(-fastest), double(at_ground), since - hurt);
        check(played.find("attackfallinit attackfall attackfallend ") != std::string::npos && highest > kMade.y + 30 && fastest < -1000, "with her under it it rises a little and stomps down");
        check(before - energy() == attack_damage("fDamageHalzynStompDown"), "that takes what it should of her");
        check(true, "and it goes back up to its path");
        return true;
    }},
    {"it stomps upward", 900, [](uint32_t since) {
        static std::string was, played;
        static float from = 0, up = 0, highest = 0;
        static uint32_t began = 0, went = 0;
        keep_others_away();
        const Halzyn it = halzyn();
        her().put_at({-1100, 14900, here().z});
        if (since < 30) return false;
        if (since == 30) check(it.attacks->begin(-1.0f, &it.ai->m_up, kAgain, StringId(""), 0), "the test has it stomp upward");
        const std::string now = plays(it.own);
        if (now != was) {
            if (now == "attacktopinit") began = since, from = it.at().y;
            if (now == "attacktop") went = since, up = it.at().y - from;
            was = now, played += now + " ", std::printf("  %u: at %.0f %.0f it plays \"%s\"\n", since, double(it.at().x), double(it.at().y), was.c_str());
        }
        highest = std::max(highest, it.at().y);
        if (went && since == went + 3) save("upward");
        if (!went || it.attacks->m_attack || std::fabs(it.at().y - kMade.y) > 5) return false;
        std::printf("  up to %.0f; before it %u steps and %.1f up; its AI has %.3f seconds and %.1f, and then %.0f a second\n", double(highest), went - began, double(up), double(it.ai->m_seconds_before), double(it.ai->m_up_before),
                    double(it.ai->m_up_a_second));
        check(std::fabs(float(went - began) / 30 - it.ai->m_seconds_before) < 0.08f && up > 10 && it.ai->m_up_before > up,
              "its AI knows how long the beginning takes; that it takes it for higher than it is is the original's: it counts on into the stomp");
        check(played.find("attacktopinit attacktop attacktopend ") != std::string::npos && highest > kMade.y + 100, "it stomps against the ceiling and comes back");
        return true;
    }},
    {"its arms", 300, [](uint32_t since) {
        const Halzyn it = halzyn();
        her().put_at({-1100, 14900, here().z});
        if (since < 30) return false;
        const float life = it.life->life();
        const HitResult arm = hits(it, kPowerBeam, "protection");
        check(arm == HitResult::kNoHarm && it.life->life() == life, "its arms keep a beam off");
        const HitResult body = hits(it, kPowerBeam, "body");
        std::printf("  a beam at an arm: %d, at its body: %d, which takes %.0f of its %.0f\n", int(arm), int(body), double(life - it.life->life()), double(life));
        check(it.life->life() < life, "its body doesn't");
        return true;
    }},
    {"it dies", 600, [](uint32_t since) {
        const Halzyn it = halzyn();
        her().put_at({-1100, 14900, here().z});
        if (since < 60) return false;
        if (since == 60) {
            int shots = 0;
            for (; shots < 90 && !it.life->is_dead(); ++shots) hits(it, kMissile, "protection");
            std::printf("  %d missiles\n", shots);
            check(it.life->is_dead(), "missiles hurt it at its arms too, and beat it");
        }
        if (since == 66) save("dies");
        if (it) return false;
        check(true, "and it is gone");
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
        game.ask_for_scenario(String("c10_samus"), String("s030_area3"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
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
    return play(4000, 12);
}
