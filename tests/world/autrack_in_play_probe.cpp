// The game itself, without a window, with an autrack of Area 3. With Samus before it it opens, aims at her with a thin line, charges and fires, which hurts her. As she is gone it closes, and missiles
// beat it. The test puts her where it is.
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/graphics/held_effect.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/autrack_ai.h"
#include "game/world/fx_component.h"

namespace {

struct Autrack {
    CEntity* own = nullptr;
    CAutrackAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    explicit operator bool() const { return ai && life; }
    Vector3 at() const { return own->place.place(); }
};
std::string plays(const CEntity* who) {
    const auto* const its = who ? dynamic_cast<const CAnimationComponent*>(who->way(Way::kAnimation)) : nullptr;
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}

Autrack autrack() {                                  // the first, near where the level is entered
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one->actor_class && one->actor_class->name == StringId("autrack")) return {one, dynamic_cast<CAutrackAIComponent*>(one->way(Way::kAI)), life_of(*one)};
    return {};
}
bool shows(const Autrack& it, const char* effect) {
    const HeldEffect* const its = dynamic_cast<CFXComponent&>(*it.own->way(Way::kFX)).effect(StringId(effect));
    return its && its->m_object.m_on;
}
bool attacks(const Autrack& it) { return plays(it.own).find("analog") == 0; }

Vector3 far_off{0, 0, 0};

const Part kParts[] = {
    {"it waits", 200, [](uint32_t since) {
        if (since == 0) far_off = here();
        if (since < 60) return false;
        const Autrack it = autrack();
        check(it && plays(it.own) == "relax" && !attacks(it) && !shows(it, "lasertarget"), "with her far off it is closed");
        return true;
    }},
    {"it fires", 900, [](uint32_t since) {
        static float before = 0, longest = 0;
        static uint32_t opened = 0, aims = 0, charges = 0;
        static std::string was;
        const Autrack it = autrack();
        if (since == 0) stands_at(her(), it.at().x + 250, it.at().y + 60), life_of(her())->set_most(499), life_of(her())->set_life(499, false), before = energy();
        const std::string now = plays(it.own);
        if (now != was) std::printf("  %u: \"%s\"\n", since, now.c_str()), was = now;
        if (!opened && now == "open") opened = since;
        if (opened && since == opened + 10) save("opens");
        const HeldEffect* const line = it.ai->m_shot.m_laser;
        if (shows(it, "lasertarget") && it.ai->m_shot.m_charged > 0) {
            if (!aims) aims = since;
            longest = std::max(longest, line->m_object.m_place.scale().x);
            if (since % 25 == 0) save("aims_" + std::to_string(since)), std::printf("  %u: charged %.2f, looks %.2f, its line is %.0f long\n", since, double(it.ai->m_shot.m_charged), double(it.ai->m_shot.m_looks), double(line->m_object.m_place.scale().x));
        }
        if (!charges && shows(it, "charge")) charges = since;
        static uint32_t fired = 0;
        if (!fired && energy() < before) {
            fired = since;
            std::printf("  %u: it opened at %u, aimed at %u, and takes %.0f; its shot is %.0f long, she %.0f off\n", since, opened, aims, double(before - energy()),
                        double(dynamic_cast<CFXComponent&>(*it.own->way(Way::kFX)).effect(StringId("laser"))->m_object.m_place.scale().x), double(std::hypot(here().x - it.at().x, here().y - it.at().y)));
            check(opened && aims > opened && charges, "it opens, aims at her with a line and charges");
            check(longest > 50, "the line is seen");
            check(fired - aims >= 60 && fired - aims < 90, "two seconds later it fires");
            check(shows(it, "laser") && before - energy() == attack_damage("fDamageAutrackShot"), "the shot is seen, and takes what it should of her");
        }
        if (fired && (since - fired) % 4 == 0) save("fires_" + std::to_string(since - fired));
        return fired && since > fired + 20;
    }},
    {"it closes", 1600, [](uint32_t since) {
        static bool closes = false;
        life_of(her())->set_life(life_of(her())->most(), false);
        const Autrack it = autrack();
        if (since == 0) stands_at(her(), it.at().x - 300, it.at().y - 250);
        if (!it) return since == 0;
        if (since % 60 == 0) std::printf("  %u: she is %.0f off, it plays \"%s\", without her %.2f\n", since, double(here().x - it.at().x), plays(it.own).c_str(), double(it.ai->m_shot.m_without));
        closes = closes || plays(it.own) == "close";
        if (!closes || attacks(it) || plays(it.own) != "relax") return false;
        std::printf("  closed after %u steps\n", since);
        check(!shows(it, "lasertarget") && !shows(it, "charge"), "without her it closes again");
        return true;
    }},
    {"it dies", 600, [](uint32_t since) {
        static float before = 0;
        const Autrack it = autrack();
        if (since == 0) stands_at(her(), it.at().x + 250, it.at().y + 60), before = it.life->life();
        if (since == 5) {
            int shots = 0;
            for (; shots < 90 && !it.life->is_dead(); ++shots) {
                Hit hit;
                hit.m_damage = 100, hit.m_kinds = kMissile, hit.m_by = &her();
                it.life->hit(hit);
            }
            std::printf("  its life was %.0f; %d missiles\n", double(before), shots);
            check(it.life->is_dead(), "missiles beat it");
        }
        if (since == 15) save("dies");
        if (since < 5 || it) return false;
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
    return play(3000, 9);
}
