// The game itself, without a window, with a ramulken of Area 3. It goes to and fro over the ground, the wall and the ceiling of its niche. With Samus on the ground of it it rolls up, rushes along all
// that at her, and hurts her. Its shell keeps a beam off, its belly doesn't. A bomb stops a rush, ice holds it as a ball, and missiles beat it. The test puts her where it is, and makes up the hits.
#include <algorithm>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/frozen_component.h"
#include "game/world/ramulken_ai.h"

namespace {

constexpr Vector2 kMade{-6074, 3200};                // where its point is

struct Ramulken {
    CEntity* own = nullptr;
    CRamulkenAIComponent* ai = nullptr;
    const CAIAttackComponent* attacks = nullptr;
    const CEnemyMovement* moves = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && attacks && moves && life; }
    Vector3 at() const { return own->place.place(); }
    bool rushes() const { return attacks->m_attack == &ai->m_rush; }
};
std::string plays(const CEntity* who) {
    const auto* const its = who ? dynamic_cast<const CAnimationComponent*>(who->way(Way::kAnimation)) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

Ramulken ramulken() {                                // the nearest to that point
    CEntity* found = nullptr;
    const auto far = [](const CEntity& of) { return std::hypot(of.place.place().x - kMade.x, of.place.place().y - kMade.y); };
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one->actor_class && one->actor_class->name == StringId("ramulken") && (!found || far(*one) < far(*found))) found = one;
    if (!found || far(*found) > 2500) return {};
    return {found, dynamic_cast<CRamulkenAIComponent*>(found->way(Way::kAI)), dynamic_cast<const CAIAttackComponent*>(found->way(Way::kAIAttack)), dynamic_cast<const CEnemyMovement*>(found->way(Way::kMovement)), life_of(*found)};
}

// It is told so by the names of its actions, of which there is one for each side.
bool plays(const Ramulken& it, const char* action) { return plays(it.own).ends_with(action); }

// Steps until it rushes, or 0 before that: she waits out of its reach until it is up on the wall, and then stands on its ground, as well as ever.
uint32_t since_rush(uint32_t since, const Ramulken& it) {
    static uint32_t began = 0;
    static bool there = false;
    if (since == 0) began = 0, there = false;
    if (!there && it.moves->walk.m_line == 1 && it.at().y > 3480 && !it.rushes()) there = true, stands_at(her(), -5900, 2950), life_of(her())->set_most(499), life_of(her())->set_life(499, false);
    if (!there) her().put_at({kMade.x + 300, kMade.y + 500, here().z});
    if (!began && there && it.rushes() && plays(it, "attack")) began = since;
    return began ? since - began + 1 : 0;
}
HitResult hits(const Ramulken& it, uint32_t kinds, const char* kind) {
    auto& colliders = dynamic_cast<CCollisionComponent&>(*it.own->way(Way::kCollision));
    Hit hit;
    hit.m_damage = 100, hit.m_kinds = kinds, hit.m_by = &her();
    for (const ColliderRow& row : colliders.m_rows) if ((row.m_kind == StringId("body")) == (std::string(kind) == "body")) hit.m_touched = row.m_collider.get();
    if (!hit.m_touched) check(false, std::string("it has its ") + kind);
    return it.life->hit(hit);
}

const Part kParts[] = {
    {"it walks", 900, [](uint32_t since) {
        static uint32_t lines = 0, turns = 0;
        static bool turned = false, rushed = false;
        her().put_at({kMade.x + 300, kMade.y + 500, here().z});
        const Ramulken it = ramulken();
        if (since < 30) return false;
        if (!it) return check(false, "there is a ramulken"), true;
        lines |= 1u << it.moves->walk.m_line, rushed = rushed || it.rushes();
        if (const bool now = plays(it, "turn180"); now != turned) turned = now, turns += now;
        if (since == 160) save("on_the_wall");
        if (since == 230) save("on_the_ceiling");
        if (turns < 3) return false;
        std::printf("  its path has %u points, it was on the lines %x of it, and turned %u times in %u steps\n", it.ai->m_path.m_points.size(), lines, turns, since);
        check(it.ai->m_path.m_points.size() == 5 && lines == 0xF && !rushed, "with her out of reach it goes over ground, wall and ceiling, to and fro");
        return true;
    }},
    {"it rushes", 900, [](uint32_t since) {
        static std::string was;
        static float fastest = 0, before = 0;
        static Vector3 at;
        const Ramulken it = ramulken();
        const uint32_t rush = since_rush(since, it);
        if (const std::string now = plays(it.own); now != was) was = now, std::printf("  %u: at %.0f %.0f it plays \"%s\"\n", since, double(it.at().x), double(it.at().y), was.c_str());
        if (it.rushes() && since % 3 == 0) save("rush_" + std::to_string(since));
        if (rush == 1) before = energy(), check(it.ai->m_reached, "within its reach she has it roll up");
        if (rush > 1) fastest = std::max(fastest, std::hypot(it.at().x - at.x, it.at().y - at.y));
        at = it.at();
        if (!rush || it.rushes()) return false;
        std::printf("  it went %.0f in %u steps, %.0f in one at most, and took %.0f of her\n", double(it.ai->m_rush.m_gone), rush, double(fastest), double(before - energy()));
        check(it.ai->m_rush.m_gone > 400 && fastest > 20, "it rushes along its path, much faster than it walks");
        check(before - energy() == attack_damage("fDamageRamulkenRushAttack"), "that takes what it should of her");
        return true;
    }},
    {"its shell", 900, [](uint32_t since) {
        const Ramulken it = ramulken();
        her().put_at({kMade.x + 300, kMade.y + 500, here().z});
        if (since < 60 || !plays(it, "walk")) return false;
        const float life = it.life->life();
        const HitResult shell = hits(it, kPowerBeam, "shell");
        check(shell == HitResult::kNoHarm && it.life->life() == life, "its shell keeps a beam off");
        const HitResult belly = hits(it, kPowerBeam, "body");
        std::printf("  a beam at its shell: %d, at its belly: %d, which takes %.0f of its %.0f\n", int(shell), int(belly), double(life - it.life->life()), double(life));
        check(it.life->life() < life, "its belly doesn't");
        return true;
    }},
    {"a bomb", 900, [](uint32_t since) {
        const Ramulken it = ramulken();
        static float life = 0, gone = 0;
        const uint32_t rush = since_rush(since, it);
        if (rush == 5) {
            life = it.life->life();
            check(hits(it, kBomb, "shell") == HitResult::kNoHarm && plays(it, "impactball") && it.life->life() == life, "a bomb in its way stops the ball, and does it no harm"), save("bomb");
            gone = it.ai->m_rush.m_gone;
        }
        if (rush < 6 || it.rushes()) return false;
        std::printf("  it had gone %.0f, and goes on after %u steps\n", double(gone), rush);
        check(it.ai->m_rush.m_gone - gone < 60, "it rolls no further");
        return true;
    }},
    {"ice", 1500, [](uint32_t since) {
        static Vector3 at;
        static bool thaws = false;
        static float moved = 0;
        const Ramulken it = ramulken();
        const uint32_t rush = since_rush(since, it);
        CFrozenComponent* const ice = frozen_of(*it.own);
        if (rush == 3) {
            Hit hit{};
            hit.m_by = &her(), hit.m_kinds = kIceBeam | kChargeBeam;
            ice->hit(hit), at = it.at();
            check(ice->is_frozen() && plays(it, "frozenball"), "in its rush it freezes as a ball");
        }
        if (rush == 10) save("frozen");
        if (rush > 3 && ice->is_frozen()) moved = std::max(moved, std::hypot(it.at().x - at.x, it.at().y - at.y));
        thaws = thaws || plays(it, "unfreezeball");
        if (rush < 4 || ice->is_frozen()) return false;
        std::printf("  it is held for %u steps, moved %.1f\n", rush - 3, double(moved));
        check(thaws && moved < 0.5f, "and is held until it thaws");
        return true;
    }},
    {"it dies", 600, [](uint32_t since) {
        const Ramulken it = ramulken();
        her().put_at({kMade.x + 300, kMade.y + 500, here().z});
        if (since < 60) return false;
        if (since == 60) {
            int shots = 0;
            for (; shots < 90 && !it.life->is_dead(); ++shots) hits(it, kMissile, "shell");
            std::printf("  %d missiles\n", shots);
            check(it.life->is_dead(), "missiles go through its shell, and beat it");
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
        game.ask_for_scenario(String("c10_samus"), String("s033_area3b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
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
    return play(5000, 13);
}
