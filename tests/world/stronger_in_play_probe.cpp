// The game itself, without a window, in Area 3 with two creatures that are stronger kinds of ones met before: a hornoad that also spits, and a gravitt that no shot makes duck.
#include <algorithm>
#include <string>

#include "by_keys.h"

#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/gravitt_ai.h"
#include "game/world/hornoad_stronger_ai.h"

namespace {

CEntity* made_by(const char* point) {
    const CEntity* const its = thing(point);
    auto* const part = its ? dynamic_cast<CSpawnPointComponent*>(its->part(StringId("SPAWNPOINT"))) : nullptr;
    return part ? part->m_last.get() : nullptr;
}
template <typename AI>
AI* ai_of(CEntity* who) { return who ? dynamic_cast<AI*>(who->way(Way::kAI)) : nullptr; }
const CAttack* attacks_with(const CEntity& who) { return dynamic_cast<const CAIAttackComponent&>(*who.way(Way::kAIAttack)).m_attack; }
std::string plays(const CEntity& who) {
    const auto* const its = dynamic_cast<const CAnimationComponent*>(who.way(Way::kAnimation));
    const Action* const now = its ? its->action_in("FullBody") : nullptr;
    return now ? now->name.c_str() : "";
}
void is_well() { life_of(her())->set_life(life_of(her())->most(), false); }
HitResult shoot(const CEntity& at, uint32_t kinds, float damage, float heat = 0, float share = 0) {
    Hit hit{};
    hit.m_by = &her(), hit.m_kinds = kinds, hit.m_damage = damage, hit.m6C = heat, hit.m70 = share;
    return life_of(at)->hit(hit);
}

constexpr const char* kHornoad = "HornoadStr_026";
constexpr const char* kGravitt = "SP_GravittAdamant_001";

const Part kParts[] = {
    // It is made once she comes, for she mustn't be where it is from the start.
    {"the hornoad is there", 200, [](uint32_t since) {
        const Vector3 there = thing(kHornoad)->place.place();
        if (since == 0) her().put_at({there.x + 2400, there.y, 0});
        if (since == 30) stands_at(her(), there.x + 500, there.y + 60);
        CEntity* const it = made_by(kHornoad);
        if (since < 40 || !it) return false;
        check(ai_of<CHornoadStrongerAIComponent>(it), "it is a stronger one");
        return true;
    }},
    // Before it, as far off as a spit goes, again and again.
    {"it spits and jumps", 1500, [](uint32_t since) {
        static uint32_t spits = 0, jumps = 0, hurt_by_spit = 0, spat = 0;
        static const CAttack* before = nullptr;
        static float energy_before = 0;
        CEntity* const it = made_by(kHornoad);
        if (!it) return check(false, "it lives"), true;
        const auto& ai = *ai_of<CHornoadStrongerAIComponent>(it);
        const Vector3 at = it->place.place();
        const CAttack* const now = attacks_with(*it);
        if (energy() < energy_before && now != &ai.m_jump && spat && since < spat + 60 && since > spat) ++hurt_by_spit, std::printf("  %u: a spit takes %.0f\n", since, double(energy_before - energy())), save("spit_hurts_" + std::to_string(hurt_by_spit));
        if (now != before) {
            before = now;
            if (now) std::printf("  %u: \"%s\", with her %.0f %.0f off\n", since, plays(*it).c_str(), double(here().x - at.x), double(here().y - at.y));
            if (now == &ai.m_spit) ++spits, spat = since;
            if (now == &ai.m_jump) ++jumps;
        }
        if (spits == 1 && now == &ai.m_spit && (since - spat) % 6 == 0) save("spits_" + std::to_string(since - spat));
        is_well(), press({});
        energy_before = energy();
        if (const float off = std::fabs(here().x - at.x); !now && since % 40 == 0 && (since == 0 || since > spat + 60) && (off < 350 || off > 800)) stands_at(her(), at.x + (it->place.angles().y < 0 ? -500.0f : 500.0f), at.y + 60);
        if ((spits < 4 || !jumps || !hurt_by_spit) && since < 1400) return false;
        std::printf("  %u spits, %u jumps, %u times a spit hurt her\n", spits, jumps, hurt_by_spit);
        check(spits >= 4 && jumps, "it spits, and at other times jumps");
        check(hurt_by_spit, "and its spit hurts her");
        return true;
    }},
    {"it dies", 400, [](uint32_t since) {
        static EntityHandle its;
        if (since == 0) its = EntityHandle(made_by(kHornoad));
        is_well();
        CEntity* const it = its.get();
        if (!it) return check(since > 20, "shots kill it"), true;
        if (since % 20 == 0 && !life_of(*it)->is_dead()) shoot(*it, kPowerBeam, 50);
        return false;
    }},
    {"to the next level", 900, [](uint32_t since) {
        static uint32_t there = 0;
        if (since == 0) g_game->ask_for_scenario(String("c10_samus"), String("s033_area3b"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        if (since < 30 || std::string(g_game->m_scenario.c_str()) != "s033_area3b" || !thing(kGravitt)) return false;
        if (!there) there = since;
        if (since < there + 100) return false;
        const Vector3 at = thing(kGravitt)->place.place();
        if (since == there + 100) her().put_at({at.x + 1600, at.y, 0});
        if (since == there + 130) stands_at(her(), at.x + 400, at.y + 60);
        CEntity* const it = made_by(kGravitt);
        if (since < there + 131 || !it) return false;
        check(ai_of<CGravittAdamantAIComponent>(it) && action_has(*it, "Buried"), "an adamant gravitt is there, buried");
        return true;
    }},
    {"it comes out and claws", 300, [](uint32_t since) {
        static uint32_t out = 0, clawed = 0;
        static bool hurt = false;
        static float before = 0;
        CEntity* const it = made_by(kGravitt);
        if (!it) return check(false, "it lives"), true;
        if (since && energy() < before) hurt = true;
        is_well(), press({});
        before = energy();
        if (!out && !action_has(*it, "Buried")) out = since + 1;
        if (since && since < 25 && since % 6 == 0) save("adamant_out_" + std::to_string(since));
        if (!clawed && attacks_with(*it) == &ai_of<CGravittAIComponent>(it)->m_claws) clawed = since;
        if (clawed && since < clawed + 20 && (since - clawed) % 6 == 0) save("adamant_claws_" + std::to_string(since - clawed));
        if (since < 200 && !(clawed && hurt && since > clawed + 60)) return false;
        std::printf("  out at %u, claws at %u\n", out, clawed);
        check(out && clawed > out && hurt, "it comes out of the ground, uses its claws and hurts her");
        return true;
    }},
    {"shots", 400, [](uint32_t since) {
        static uint32_t shot = 0;
        CEntity* const it = made_by(kGravitt);
        if (!it) return check(false, "it lives"), true;
        is_well(), press({});
        const float life = life_of(*it)->life();
        if (!shot) {
            if (attacks_with(*it) || !plays(*it).ends_with("walk")) {
                if (since % 100 == 99) stands_at(her(), it->place.place().x + 500, it->place.place().y + 60);
                return false;
            }
            shot = since + 1;
            bool any = false;
            for (const uint32_t kinds : {kPowerBeam, kIceBeam, kMissile}) any = any || shoot(*it, kinds, 100) != HitResult::kNoHarm;
            check(!any && life_of(*it)->life() == life && shield_of(*it)->m_heat == 0, "it has a shield, and beams and missiles that don't heat it do no harm");
            check(shoot(*it, kIceBeam, 100, 1, 1) == HitResult::kNoHarm && shield_of(*it)->m_heat == 0, "nor would the Ice Beam even if it did");
            check(plays(*it).ends_with("walk"), "it doesn't hide in its shell for any of them");
            return false;
        }
        if (since < shot + 5) return false;
        save("adamant_shot");
        return true;
    }},
    {"it is heated", 200, [](uint32_t since) {           // shots that heat its shield, a third at a time
        static EntityHandle its;
        static uint32_t died = 0;
        if (since == 0) its = EntityHandle(made_by(kGravitt));
        is_well();
        CEntity* const it = its.get();
        if (!it) return check(died && since > died + 5, "it is gone when the action of its death is over"), true;
        if (since % 4 || died) return false;
        const bool closed = shield_of(*it)->m_heat < 0.99f;
        const HitResult answer = shoot(*it, kWaveBeam, 20, 1, 0.34f);
        if (since == 4) save("adamant_heated");
        if (life_of(*it)->is_dead()) died = since, check(answer == HitResult::kHurt && shield_of(*it)->m_is_through, "once its shield is hot through a shot kills it"), save("adamant_dies");
        else if (!closed) check(false, "it dies");
        return false;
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
    return play(3000, 12);
}
