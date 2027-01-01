// The Metroid Queen's balls of plasma, on the requests of tests/world/queen_balls.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <array>
#include <bit>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_effect_in_pass.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_classes.h"
#include "game/world/attack_component.h"
#include "game/world/fx_component.h"
#include "game/world/queen_ai.h"
#include "game/world/queen_plasma_balls.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

// An effect that says when its particles are asked for: here that is only to end them.
struct Noted : ModelEffectInPass {
    std::string name;
    explicit Noted(std::string name) : name(std::move(name)) {}
    ParticleSystem* particles() override { return std::printf("off %s\n", name.c_str()), nullptr; }
};
struct Attack : CAttackComponent {
    using CAttackComponent::took_life;
};
struct Collision : CCollisionComponent {
    void enable(bool on) override { std::printf("touches %d\n", on); }
};
void say(const char* what, const Vector3& it) { std::printf("%s %x %x %x\n", what, bits(it.x), bits(it.y), bits(it.z)); }

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    lua_newtable(lua::g_state);
    lua_pushcclosure(lua::g_state, [](lua_State* state) {
        std::printf("script Queen.OnProjectileEntityCollision");
        for (int i = 1; i <= 3; ++i) {
            const auto its = std::bit_cast<std::array<uint32_t, 2>>(double(lua_tonumber(state, i)));
            std::printf(" %x %x", its[0], its[1]);
        }
        return std::puts(""), 0;
    }, 0);
    lua_setfield(lua::g_state, -2, "OnProjectileEntityCollision");
    lua_setfield(lua::g_state, LUA_GLOBALSINDEX, "Queen");
    Actor file("queenplasmaballs", "CQueenPlasmaBalls", "PLASMABALLS");
    file::Registry files;
    files.add(std::make_unique<file::StorageDevice>(StringId("memory"), &file))->open();
    ActorClasses& classes = *new ActorClasses(files);
    classes.load(StringId("queenplasmaballs"), "memory:queenplasmaballs");

    CEntity &queen = *new CEntity, &balls = *new CEntity;   // all of these stay to the end
    queen.on = balls.on = true, queen.waits_for_group = balls.waits_for_group = false;
    auto& ai = *new CQueenAIComponent;
    ai.entity = &queen, queen.ways[size_t(Way::kAI)] = &ai;
    auto& at_play = *new CQueenComboAttack;
    auto& combo = *new CQueenCombo;
    CQueenPlasmaBallsAttack& attack = ai.m_plasma_balls;
    attack.m_entity = &queen;

    auto& part = *new CQueenPlasmaBalls;
    auto& part_so = *new CCharClassQueenPlasmaBalls;
    part_so.name = StringId("PLASMABALLS"), part.settings = &part_so, part.entity = &balls;
    auto& effects = *new CFXComponent;
    for (const char* const kind : {"ball0", "leak0"})
        for (int i = 1; i <= 8; ++i) {
            const std::string name = kind + std::to_string(i);
            effects.m_kept.push_back({.m_effect = new HeldEffect(std::make_unique<Noted>(name), HeldEffect::kModel), .m_name = StringId(name.c_str())});
        }
    balls.ways[size_t(Way::kFX)] = &effects, balls.ways[size_t(Way::kCollision)] = new Collision;
    auto& hurts = *new Attack;
    hurts.entity = &balls, balls.ways[size_t(Way::kAttack)] = &hurts;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "queen") {
            ai.m_combos.m_combo = words.next() ? &combo : nullptr, ai.m_combos.m_count = int32_t(words.next());
            const uint32_t which = words.next();
            ai.m_combos.m_attack = which ? &at_play : nullptr, at_play.m_attack = which == 1 ? static_cast<CAttack*>(&attack) : &ai.m_crushing;
            at_play.m_seconds = words.real();
        } else if (what == "event") {
            g_actor_classes = words.next() ? &classes : nullptr;
            const bool has_part = words.next();
            const float x = words.real(), y = words.real();
            queen.put_at({x, y, words.real()}), queen.face({0, words.real(), 0});
            CTunableAbilityPhaseDisplacement::s_tunable.queen_factor = words.real();
            const size_t before = game_entities().m_waiting.size();
            attack.event_148();
            std::puts("makes queenplasmaballs");
            if (game_entities().m_waiting.size() > before) {
                CEntity& made = *game_entities().m_waiting.back();
                say("at", made.place.place()), say("turned", made.place.angles());
                std::printf("drifts %x\n", bits(made.drift_factor));
                const auto* const its = dynamic_cast<const CQueenPlasmaBalls*>(made.part(StringId("PLASMABALLS")));
                // It goes on with the one part that all requests are for.
                if (has_part && its->m_queen) part.m_queen = its->m_queen, part.m_seconds = its->m_seconds;
                game_entities().m_waiting.pop_back();
            }
        } else if (what == "owner") {
            part.set_owner(words.next() ? &queen : nullptr);
        } else if (what == "prepares") {
            part.prepare();
        } else if (what == "hurts") {
            const float x = words.real(), y = words.real();
            balls.put_at({x, y, words.real()});
            hurts.took_life(1, queen, Hit{});
        } else if (what == "begins") {
            part.begin_play();
        } else if (what == "renews") {
            part.renew();
        } else if (what == "away") {
            part.put_away();
        } else if (what == "steps") {
            const float delta = words.real();
            balls.seconds_left = words.real();
            part.step(delta);
            std::printf("goes in %x\n", bits(balls.seconds_left));
        }
        std::printf("lived %x for %x combo %d hers %d known %d\n", bits(part.m_lived), bits(part.m_seconds), part.m_combo, bool(part.m_queen), ai.m_balls.get() == &balls);
        std::puts("."), std::fflush(stdout);
    }
    std::_Exit(0);                                   // what stays knows of what is on the stack
}
